#include "autoplay/Autoplay.hpp"
#include "core/Logger.hpp"

#include <windows.h>
#include <chrono>
#include <cmath>
#include <random>
#include <algorithm>

namespace lca {

AutoplayController::AutoplayController() = default;

AutoplayController::~AutoplayController() {
    emergencyStop();
    if (worker_.joinable()) worker_.join();
}

void AutoplayController::setEnabled(bool enabled) {
    if (enabled) {
        abortFlag_.store(false);
        enabled_.store(true);
        LCA_LOG_INFO("Autoplay", "Autoplay enabled");
    } else {
        emergencyStop();
    }
}

void AutoplayController::emergencyStop() {
    bool wasEnabled = enabled_.exchange(false);
    abortFlag_.store(true);
    if (wasEnabled) {
        LCA_LOG_INFO("Autoplay", "Autoplay stopped (emergency/hotkey/keypress)");
    }
}

std::string AutoplayController::lastExecutedFen() const {
    std::lock_guard<std::mutex> lock(fenMutex_);
    return lastExecutedFen_;
}

bool AutoplayController::sleepInterruptible(int ms) {
    if (ms <= 0) return enabled_.load() && !abortFlag_.load();
    int slept = 0;
    while (slept < ms) {
        if (!enabled_.load() || abortFlag_.load()) return false;
        int step = std::min(12, ms - slept);
        std::this_thread::sleep_for(std::chrono::milliseconds(step));
        slept += step;
    }
    return enabled_.load() && !abortFlag_.load();
}

void AutoplayController::triggerMoveIfReady(
    const BoardState& board,
    const std::string& fen,
    const EngineSnapshot& snap,
    const RectI& boardRegion,
    bool boardFlipped,
    Side playerSide,
    const AutoplayConfig& cfg) {

    if (!enabled_.load() || abortFlag_.load() || executing_.load()) return;
    if (!boardRegion.valid() || snap.bestMoveUci.empty()) return;

    // Never move on the opponent's turn
    if (playerSide != Side::None && board.sideToMove != playerSide) return;

    {
        std::lock_guard<std::mutex> lock(fenMutex_);
        if (fen == lastExecutedFen_) return;
    }

    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);

    // Humanized move selection (optional softmax / eval-weighted top-N + casual inaccuracy)
    ChessMove chosen = ChessMove::fromUci(snap.bestMoveUci);
    if (snap.lines.size() > 1) {
        int topN = std::clamp(cfg.randomizeTopN, 1, static_cast<int>(snap.lines.size()));
        bool allowCasual = (cfg.casualInaccuracyChance > 0.0f && u01(rng) < cfg.casualInaccuracyChance);
        if (allowCasual && snap.lines.size() >= 2) {
            size_t idx = std::min<size_t>(snap.lines.size() - 1, (u01(rng) < 0.7f) ? 1 : 2);
            if (!snap.lines[idx].movesUci.empty()) {
                chosen = ChessMove::fromUci(snap.lines[idx].movesUci[0]);
            }
        } else if (topN > 1) {
            int bestCp = snap.lines[0].scoreCp;
            std::vector<const PvLine*> cands;
            std::vector<double> weights;
            for (int i = 0; i < topN; ++i) {
                const auto& line = snap.lines[i];
                if (line.movesUci.empty()) continue;
                int loss = bestCp - line.scoreCp;
                if (loss <= cfg.maxCpLoss) {
                    cands.push_back(&line);
                    double w = cfg.softmaxSelection ? std::exp(-static_cast<double>(std::max(0, loss)) / 22.0) : 1.0;
                    weights.push_back(w);
                }
            }
            if (cands.size() > 1) {
                std::discrete_distribution<size_t> dist(weights.begin(), weights.end());
                chosen = ChessMove::fromUci(cands[dist(rng)]->movesUci[0]);
            }
        }
    }

    if (!chosen.valid()) return;

    // Never click/move an opponent's piece or an empty square
    Piece moving = board.at(chosen.from);
    if (moving.empty()) return;
    if (playerSide != Side::None && moving.side != playerSide) return;

    // Compute dynamic complexity/tempo factor before launching thread
    float complexity = 1.0f;
    if (cfg.complexityScaling) {
        if (board.inCheck(board.sideToMove)) complexity += 0.25f;
        if (snap.lines.size() >= 2) {
            int gap = std::abs(snap.lines[0].scoreCp - snap.lines[1].scoreCp);
            if (gap < 30) complexity += 0.22f; // Close decision takes a bit longer
        }
        if (board.fullmoveNumber <= cfg.openingFastMoves) {
            complexity *= std::clamp(cfg.openingSpeedMult, 0.35f, 1.0f);
        }
    }
    AutoplayConfig effCfg = cfg;
    effCfg.minDelayMs = std::max(40, static_cast<int>(cfg.minDelayMs * complexity));
    effCfg.maxDelayMs = std::max(effCfg.minDelayMs + 30, static_cast<int>(cfg.maxDelayMs * complexity));

    if (worker_.joinable()) worker_.join();
    {
        std::lock_guard<std::mutex> lock(fenMutex_);
        lastExecutedFen_ = fen;
    }
    executing_.store(true);
    worker_ = std::thread(&AutoplayController::executeMoveAsync, this, fen, chosen, boardRegion, boardFlipped, effCfg);
}

void AutoplayController::sendMouseMoveAbs(float screenX, float screenY) {
    int vLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vTop  = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vW    = std::max(2, GetSystemMetrics(SM_CXVIRTUALSCREEN));
    int vH    = std::max(2, GetSystemMetrics(SM_CYVIRTUALSCREEN));

    LONG normX = static_cast<LONG>(((screenX - vLeft) * 65535.0f) / (vW - 1));
    LONG normY = static_cast<LONG>(((screenY - vTop)  * 65535.0f) / (vH - 1));

    INPUT inp{};
    inp.type = INPUT_MOUSE;
    inp.mi.dx = std::clamp(normX, 0L, 65535L);
    inp.mi.dy = std::clamp(normY, 0L, 65535L);
    inp.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    SendInput(1, &inp, sizeof(INPUT));
}

void AutoplayController::sendMouseButton(bool down) {
    INPUT inp{};
    inp.type = INPUT_MOUSE;
    inp.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    SendInput(1, &inp, sizeof(INPUT));
}

void AutoplayController::moveCursorHumanized(float toX, float toY, const AutoplayConfig& cfg) {
    POINT cur{};
    GetCursorPos(&cur);
    float sx = static_cast<float>(cur.x);
    float sy = static_cast<float>(cur.y);

    float dx = toX - sx;
    float dy = toY - sy;
    float dist = std::sqrt(dx * dx + dy * dy);
    if (dist < 2.0f) {
        sendMouseMoveAbs(toX, toY);
        return;
    }

    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> uni(-1.0f, 1.0f);
    std::normal_distribution<float> jitter(0.0f, std::max(0.0f, cfg.jitterPx));

    // Perpendicular control points for natural wrist arc
    float nx = -dy / dist;
    float ny =  dx / dist;
    float arc = dist * cfg.curveFactor * uni(rng);
    float c1x = sx + dx * 0.28f + nx * arc;
    float c1y = sy + dy * 0.28f + ny * arc;
    float c2x = sx + dx * 0.72f + nx * arc * 0.45f;
    float c2y = sy + dy * 0.72f + ny * arc * 0.45f;

    // Fitts's Law inspired movement duration
    float speed = std::clamp(cfg.mouseSpeed, 0.25f, 3.0f);
    float fittsMs = (115.0f + 95.0f * std::log2(1.0f + dist / 42.0f)) / speed;
    int totalMs = static_cast<int>(std::clamp(fittsMs, 65.0f, 700.0f));
    int steps = std::clamp(totalMs / 7, 12, 95);

    for (int i = 1; i <= steps; ++i) {
        if (!enabled_.load() || abortFlag_.load()) return;
        float t = static_cast<float>(i) / steps;
        // Minimum-jerk velocity profile (ultra-smooth biological acceleration & deceleration)
        float t2 = t * t;
        float t3 = t2 * t;
        float u = t3 * (10.0f + t * (-15.0f + 6.0f * t));
        float inv = 1.0f - u;
        float px = inv * inv * inv * sx + 3.0f * inv * inv * u * c1x + 3.0f * inv * u * u * c2x + u * u * u * toX;
        float py = inv * inv * inv * sy + 3.0f * inv * inv * u * c1y + 3.0f * inv * u * u * c2y + u * u * u * toY;
        if (i < steps) {
            float jFade = std::sin(t * 3.14159f);
            px += jitter(rng) * jFade;
            py += jitter(rng) * jFade;
        }
        sendMouseMoveAbs(px, py);
        if (!sleepInterruptible(std::max(4, totalMs / steps))) return;
    }
}

void AutoplayController::executeMoveAsync(
    std::string,
    ChessMove move,
    RectI boardRegion,
    bool boardFlipped,
    AutoplayConfig cfg) {

    auto cleanup = [&]() { executing_.store(false); };

    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> prob(0.0f, 1.0f);

    // Skewed log-normal reaction delay (faster typical moves + natural longer tail)
    int lo = std::min(cfg.minDelayMs, cfg.maxDelayMs);
    int hi = std::max(cfg.minDelayMs, cfg.maxDelayMs);
    std::lognormal_distribution<double> skewDist(0.0, 0.55);
    double sample = std::clamp((skewDist(rng) - 0.35) / 2.2, 0.0, 1.0);
    int waitMs = lo + static_cast<int>(sample * (hi - lo));

    // Occasional natural "double check" think pause
    if (prob(rng) < cfg.thinkPauseChance && cfg.thinkPauseExtraMs > 0) {
        std::uniform_int_distribution<int> extra(cfg.thinkPauseExtraMs / 3, cfg.thinkPauseExtraMs);
        waitMs += extra(rng);
    }

    if (!sleepInterruptible(waitMs)) { cleanup(); return; }

    float sqW = boardRegion.w / 8.0f;
    float sqH = boardRegion.h / 8.0f;
    std::normal_distribution<float> sqOff(0.0f, 0.11f);

    auto squareCenter = [&](Square sq) -> Vec2f {
        int col = boardFlipped ? (7 - sq.file) : sq.file;
        int row = boardFlipped ? sq.rank : (7 - sq.rank);
        float ox = std::clamp(sqOff(rng), -0.24f, 0.24f);
        float oy = std::clamp(sqOff(rng), -0.24f, 0.24f);
        return {
            boardRegion.x + (col + 0.5f + ox) * sqW,
            boardRegion.y + (row + 0.5f + oy) * sqH
        };
    };

    Vec2f fromPt = squareCenter(move.from);
    Vec2f toPt   = squareCenter(move.to);

    moveCursorHumanized(fromPt.x, fromPt.y, cfg);
    if (!enabled_.load() || abortFlag_.load()) { cleanup(); return; }

    // Brief natural hover settle before clicking piece
    int hoverMs = std::max(0, static_cast<int>(cfg.hoverSettleMs * (0.6f + prob(rng) * 0.8f)));
    if (!sleepInterruptible(hoverMs)) { cleanup(); return; }

    std::uniform_int_distribution<int> holdDist(
        std::min(cfg.clickHoldMinMs, cfg.clickHoldMaxMs),
        std::max(cfg.clickHoldMinMs, cfg.clickHoldMaxMs));

    bool useDrag = cfg.mixedDragMode ? (prob(rng) < cfg.dragChance) : cfg.dragPieces;

    if (useDrag) {
        sendMouseButton(true);
        if (!sleepInterruptible(holdDist(rng))) { sendMouseButton(false); cleanup(); return; }
        if (prob(rng) < cfg.overshootChance) {
            std::uniform_real_distribution<float> ov(-0.28f, 0.28f);
            moveCursorHumanized(toPt.x + sqW * ov(rng), toPt.y + sqH * ov(rng), cfg);
            if (!sleepInterruptible(42)) { sendMouseButton(false); cleanup(); return; }
        }
        moveCursorHumanized(toPt.x, toPt.y, cfg);
        if (!sleepInterruptible(std::max(18, hoverMs / 2))) { sendMouseButton(false); cleanup(); return; }
        sendMouseButton(false);
    } else {
        sendMouseButton(true);
        if (!sleepInterruptible(holdDist(rng))) { sendMouseButton(false); cleanup(); return; }
        sendMouseButton(false);

        if (!sleepInterruptible(holdDist(rng) + 38)) { cleanup(); return; }

        if (prob(rng) < cfg.overshootChance) {
            std::uniform_real_distribution<float> ov(-0.28f, 0.28f);
            moveCursorHumanized(toPt.x + sqW * ov(rng), toPt.y + sqH * ov(rng), cfg);
            if (!sleepInterruptible(48)) { cleanup(); return; }
        }
        moveCursorHumanized(toPt.x, toPt.y, cfg);
        if (!enabled_.load() || abortFlag_.load()) { cleanup(); return; }
        if (!sleepInterruptible(std::max(15, hoverMs / 2))) { cleanup(); return; }
        sendMouseButton(true);
        if (!sleepInterruptible(holdDist(rng))) { sendMouseButton(false); cleanup(); return; }
        sendMouseButton(false);
    }

    cleanup();
}

} // namespace lca
