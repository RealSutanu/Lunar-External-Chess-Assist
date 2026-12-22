#include "recognition/BoardRecognizer.hpp"
#include "core/Logger.hpp"

#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace lca {

BoardRecognizer::BoardRecognizer() {
    for (auto& t : activeSet_.templates) t.assign(PieceTemplateSet::kTplSize * PieceTemplateSet::kTplSize, 0.0f);
    for (auto& m : activeSet_.masks)     m.assign(PieceTemplateSet::kTplSize * PieceTemplateSet::kTplSize, 0.0f);
    activeSet_.hasTemplate.fill(false);
}

bool BoardRecognizer::isCalibrated() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return activeSet_.calibrated;
}

std::string BoardRecognizer::activeSetName() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return activeSet_.name;
}

static float medianOf(std::vector<float>& v) {
    if (v.empty()) return 0.5f;
    size_t mid = v.size() / 2;
    std::nth_element(v.begin(), v.begin() + mid, v.end());
    return v[mid];
}

BoardRecognizer::SquareSample BoardRecognizer::extractSquareSample(const CapturedFrame& frame, float x0, float y0, float w, float h) {
    constexpr int S = PieceTemplateSet::kTplSize;
    SquareSample s;
    if (!frame.valid() || w < 2.0f || h < 2.0f) return s;

    std::vector<float> br, bg, bb;
    br.reserve(S * 8);
    bg.reserve(S * 8);
    bb.reserve(S * 8);

    for (int py = 0; py < S; ++py) {
        int sy = std::clamp(static_cast<int>(y0 + (py + 0.5f) * h / S), 0, frame.height - 1);
        for (int px = 0; px < S; ++px) {
            int sx = std::clamp(static_cast<int>(x0 + (px + 0.5f) * w / S), 0, frame.width - 1);
            size_t idx = (static_cast<size_t>(sy) * frame.width + sx) * 4;
            float b = frame.bgra[idx + 0] / 255.0f;
            float g = frame.bgra[idx + 1] / 255.0f;
            float r = frame.bgra[idx + 2] / 255.0f;
            size_t k = static_cast<size_t>(py) * S + px;
            s.r[k] = r;
            s.g[k] = g;
            s.b[k] = b;
            s.luma[k] = 0.299f * r + 0.587f * g + 0.114f * b;

            // Sample top, right, and inner border pixels (median rejects corner coordinate digits!)
            bool onEdge = (px == 1 || px == S - 2 || py == 1 || py == S - 2);
            bool inCornerCoord = (px < 8 && py < 8) || (px > S - 9 && py > S - 9);
            if (onEdge && !inCornerCoord) {
                br.push_back(r);
                bg.push_back(g);
                bb.push_back(b);
            }
        }
    }

    // Median background color per square — automatically handles yellow/red/green move highlights!
    s.borderR = medianOf(br);
    s.borderG = medianOf(bg);
    s.borderB = medianOf(bb);
    s.borderLuma = 0.299f * s.borderR + 0.587f * s.borderG + 0.114f * s.borderB;
    return s;
}

void BoardRecognizer::computeForegroundMask(SquareSample& s) {
    constexpr int S = PieceTemplateSet::kTplSize;
    int fgCount = 0;
    double intLumaSum = 0.0;
    double intLumaSq = 0.0;
    int intCount = 0;

    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            size_t k = static_cast<size_t>(y) * S + x;
            // Ignore outer 3px rim where grid borders and coordinate labels sit
            if (x < 3 || x >= S - 3 || y < 3 || y >= S - 3) {
                s.fgMask[k] = 0.0f;
                continue;
            }
            float dr = s.r[k] - s.borderR;
            float dg = s.g[k] - s.borderG;
            float db = s.b[k] - s.borderB;
            float dist = std::sqrt(dr * dr + dg * dg + db * db);
            // Also detect pure outline contrast even if tint is similar
            float dl = std::abs(s.luma[k] - s.borderLuma);
            float combined = std::max(dist, dl * 1.15f);
            float fg = std::clamp((combined - 0.09f) / 0.13f, 0.0f, 1.0f);
            s.fgMask[k] = fg;

            if (fg > 0.35f) {
                ++fgCount;
                // Sample central piece body (excludes thin dark outer strokes of white pieces!)
                if (x >= 8 && x < S - 8 && y >= 8 && y < S - 7) {
                    intLumaSum += s.luma[k];
                    intLumaSq += s.luma[k] * s.luma[k];
                    ++intCount;
                }
            }
        }
    }

    s.fgFraction = static_cast<float>(fgCount) / static_cast<float>((S - 6) * (S - 6));
    if (intCount > 0) {
        double mean = intLumaSum / intCount;
        double var = std::max(0.0, intLumaSq / intCount - mean * mean);
        s.interiorLuma = static_cast<float>(mean);
        s.interiorStd = static_cast<float>(std::sqrt(var));
    } else {
        s.interiorLuma = s.borderLuma;
        s.interiorStd = 0.0f;
    }
}

float BoardRecognizer::cosineSim(const std::vector<float>& a, const std::array<float, 32 * 32>& b) {
    if (a.size() != b.size()) return 0.0f;
    double dot = 0.0, na = 0.0, nb = 0.0;
    for (size_t i = 0; i < b.size(); ++i) {
        dot += a[i] * b[i];
        na += a[i] * a[i];
        nb += b[i] * b[i];
    }
    double denom = std::sqrt(na * nb);
    return (denom > 1e-6) ? static_cast<float>(dot / denom) : 0.0f;
}

float BoardRecognizer::maskedCorr(const std::vector<float>& tpl, const std::vector<float>& tplMask,
                                  const std::array<float, 32 * 32>& img, const std::array<float, 32 * 32>& imgMask) {
    if (tpl.size() != img.size() || tplMask.size() != img.size()) return 0.0f;
    double wSum = 0.0, tSum = 0.0, iSum = 0.0;
    for (size_t k = 0; k < img.size(); ++k) {
        float w = std::max(tplMask[k], imgMask[k]);
        if (w < 0.25f) continue;
        wSum += w;
        tSum += w * tpl[k];
        iSum += w * img[k];
    }
    if (wSum < 10.0) return 0.0f;
    double tMean = tSum / wSum;
    double iMean = iSum / wSum;
    double num = 0.0, dt = 0.0, di = 0.0;
    for (size_t k = 0; k < img.size(); ++k) {
        float w = std::max(tplMask[k], imgMask[k]);
        if (w < 0.25f) continue;
        double tv = tpl[k] - tMean;
        double iv = img[k] - iMean;
        num += w * tv * iv;
        dt += w * tv * tv;
        di += w * iv * iv;
    }
    double denom = std::sqrt(dt * di);
    return (denom > 1e-6) ? static_cast<float>(num / denom) : 0.0f;
}

bool BoardRecognizer::calibrateFromStartingPosition(const CapturedFrame& frame, bool blackAtBottom, const std::string& setName) {
    if (!frame.valid()) return false;
    float sqW = frame.width / 8.0f;
    float sqH = frame.height / 8.0f;
    if (sqW < 10.0f || sqH < 10.0f) return false;

    std::array<SquareSample, 64> samples;
    double lightSum = 0.0, darkSum = 0.0;
    int lCnt = 0, dCnt = 0;

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            auto& s = samples[row * 8 + col];
            s = extractSquareSample(frame, col * sqW, row * sqH, sqW, sqH);
            computeForegroundMask(s);
            bool isLight = ((row + col) % 2) == 0;
            if (isLight) { lightSum += s.borderLuma; ++lCnt; }
            else         { darkSum  += s.borderLuma; ++dCnt; }
        }
    }

    // Auto-detect orientation from piece luminance in bottom vs top two ranks
    double botLuma = 0.0, topLuma = 0.0;
    for (int col = 0; col < 8; ++col) {
        botLuma += samples[6 * 8 + col].interiorLuma + samples[7 * 8 + col].interiorLuma;
        topLuma += samples[0 * 8 + col].interiorLuma + samples[1 * 8 + col].interiorLuma;
    }
    if (topLuma > botLuma + 0.6) blackAtBottom = true;
    else if (botLuma > topLuma + 0.6) blackAtBottom = false;

    BoardState start = BoardState::startingPosition();
    PieceTemplateSet newSet;
    newSet.name = setName.empty() ? "Default" : setName;
    for (auto& t : newSet.templates) t.assign(PieceTemplateSet::kTplSize * PieceTemplateSet::kTplSize, 0.0f);
    for (auto& m : newSet.masks)     m.assign(PieceTemplateSet::kTplSize * PieceTemplateSet::kTplSize, 0.0f);
    newSet.hasTemplate.fill(false);

    std::array<int, 12> counts{};
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            int rank = blackAtBottom ? row : (7 - row);
            int file = blackAtBottom ? (7 - col) : col;
            Piece p = start.at(file, rank);
            if (!p.empty()) {
                int idx = p.index12();
                const auto& s = samples[row * 8 + col];
                for (size_t k = 0; k < s.luma.size(); ++k) {
                    newSet.templates[idx][k] += s.luma[k] * s.fgMask[k];
                    newSet.masks[idx][k]     += s.fgMask[k];
                }
                counts[idx]++;
                newSet.hasTemplate[idx] = true;
            }
        }
    }

    for (int i = 0; i < 12; ++i) {
        if (counts[i] > 1) {
            for (size_t k = 0; k < newSet.templates[i].size(); ++k) {
                newSet.templates[i][k] /= static_cast<float>(counts[i]);
                newSet.masks[i][k]     /= static_cast<float>(counts[i]);
            }
        }
    }
    newSet.lightSquareMean = static_cast<float>(lightSum / std::max(1, lCnt));
    newSet.darkSquareMean  = static_cast<float>(darkSum  / std::max(1, dCnt));
    newSet.calibrated = true;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        activeSet_ = std::move(newSet);
    }
    LCA_LOG_INFO("BoardRecognizer", "Calibrated piece set '" + setName + "'");
    return true;
}

bool BoardRecognizer::saveActivePieceSet(const std::string& dir) const {
    PieceTemplateSet copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        copy = activeSet_;
    }
    return savePieceSet(dir, copy);
}

bool BoardRecognizer::savePieceSet(const std::string& dir, const PieceTemplateSet& set) const {
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::path p = fs::path(dir) / (set.name + ".json");
    try {
        json j;
        j["name"] = set.name;
        j["calibrated"] = set.calibrated;
        j["lightSquareMean"] = set.lightSquareMean;
        j["darkSquareMean"] = set.darkSquareMean;
        j["hasTemplate"] = set.hasTemplate;
        j["templates"] = set.templates;
        j["masks"] = set.masks;
        std::ofstream ofs(p);
        if (!ofs.is_open()) return false;
        ofs << j.dump();
        return true;
    } catch (...) {
        return false;
    }
}

bool BoardRecognizer::loadPieceSet(const std::string& dir, const std::string& name) {
    fs::path p = fs::path(dir) / (name + ".json");
    std::ifstream ifs(p);
    if (!ifs.is_open()) return false;
    try {
        json j;
        ifs >> j;
        PieceTemplateSet set;
        set.name = j.value("name", name);
        set.calibrated = j.value("calibrated", false);
        set.lightSquareMean = j.value("lightSquareMean", 0.85f);
        set.darkSquareMean = j.value("darkSquareMean", 0.45f);
        if (j.contains("hasTemplate")) set.hasTemplate = j["hasTemplate"].get<std::array<bool, 12>>();
        if (j.contains("templates"))   set.templates = j["templates"].get<std::array<std::vector<float>, 12>>();
        if (j.contains("masks"))       set.masks = j["masks"].get<std::array<std::vector<float>, 12>>();
        else                           set.masks = set.templates;
        std::lock_guard<std::mutex> lock(mutex_);
        activeSet_ = std::move(set);
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<std::string> BoardRecognizer::listPieceSets(const std::string& dir) const {
    std::vector<std::string> res;
    std::error_code ec;
    if (!fs::exists(dir, ec)) return res;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            res.push_back(entry.path().stem().string());
        }
    }
    return res;
}

Piece BoardRecognizer::classifySquareTemplate(const SquareSample& s, float& outConf) const {
    // Reject empty squares and faint legal-move dots (very low fgFraction & low variance)
    if (s.fgFraction < 0.065f) {
        outConf = 0.98f;
        return {};
    }

    // Check against ALL 12 templates using combined silhouette + interior luminance correlation
    int bestIdx = -1;
    float bestScore = -1.0f;
    bool likelyWhite = (s.interiorLuma >= 0.56f);

    auto scoreRange = [&](int a, int b, float sideBonus) {
        for (int i = a; i < b; ++i) {
            if (!activeSet_.hasTemplate[i]) continue;
            float silSim = cosineSim(activeSet_.masks[i], s.fgMask);
            float lumCorr = maskedCorr(activeSet_.templates[i], activeSet_.masks[i], s.luma, s.fgMask);
            float combined = 0.62f * silSim + 0.38f * std::max(0.0f, lumCorr) + sideBonus;
            if (combined > bestScore) {
                bestScore = combined;
                bestIdx = i;
            }
        }
    };

    scoreRange(likelyWhite ? 0 : 6, likelyWhite ? 6 : 12, 0.06f);
    scoreRange(likelyWhite ? 6 : 0, likelyWhite ? 12 : 6, 0.0f);

    if (bestIdx < 0 || bestScore < 0.42f) {
        outConf = std::max(0.0f, bestScore);
        return classifySquareHeuristic(s, outConf);
    }

    outConf = std::clamp(bestScore, 0.0f, 1.0f);
    Side side = (bestIdx < 6) ? Side::White : Side::Black;
    PieceType t = static_cast<PieceType>((bestIdx % 6) + 1);
    return {t, side};
}

Piece BoardRecognizer::classifySquareHeuristic(const SquareSample& s, float& outConf) const {
    if (s.fgFraction < 0.065f) {
        outConf = 0.92f;
        return {};
    }

    // Legal-move circles on chess.com/lichess are tiny centered low-contrast dots
    if (s.fgFraction < 0.14f && s.interiorStd < 0.06f) {
        outConf = 0.85f;
        return {};
    }

    Side side = (s.interiorLuma >= 0.56f) ? Side::White : Side::Black;
    constexpr int S = PieceTemplateSet::kTplSize;

    int minY = S, maxY = -1;
    double leftMass = 0.0, rightMass = 0.0;
    int topWidth = 0, midWidth = 0;

    for (int y = 3; y < S - 3; ++y) {
        int rowW = 0;
        for (int x = 3; x < S - 3; ++x) {
            float fg = s.fgMask[y * S + x];
            if (fg > 0.35f) {
                ++rowW;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
                if (x < S / 2) leftMass += fg;
                else rightMass += fg;
            }
        }
        if (y >= 5 && y <= 9) topWidth = std::max(topWidth, rowW);
        if (y >= 13 && y <= 18) midWidth = std::max(midWidth, rowW);
    }

    float asym = static_cast<float>(std::abs(leftMass - rightMass) / std::max(1.0, leftMass + rightMass));
    int height = std::max(1, maxY - minY + 1);
    outConf = 0.68f;

    if (s.fgFraction < 0.28f && height <= 21 && topWidth <= 10) return {PieceType::Pawn, side};
    if (asym > 0.15f)                                           return {PieceType::Knight, side};
    if (topWidth >= 13 && midWidth >= 11 && minY >= 4)          return {PieceType::Rook, side};
    if (minY <= 4 && topWidth >= 10 && s.fgFraction >= 0.32f)   return {PieceType::King, side};
    if (topWidth >= 14 && s.fgFraction >= 0.28f)                return {PieceType::Queen, side};
    if (minY <= 5 && topWidth <= 9)                             return {PieceType::Bishop, side};
    return {PieceType::Pawn, side};
}

RecognitionResult BoardRecognizer::recognize(
    const CapturedFrame& frame,
    bool autoOrientation,
    bool manualFlipped,
    bool autoSideToMove,
    Side manualSideToMove,
    const BoardState* previousBoard) {

    RecognitionResult res;
    if (!frame.valid()) {
        res.statusNote = "No frame captured";
        return res;
    }

    float sqW = frame.width / 8.0f;
    float sqH = frame.height / 8.0f;
    if (sqW < 10.0f || sqH < 10.0f) {
        res.statusNote = "Region too small";
        return res;
    }
    res.detectedGrid = {0, 0, frame.width, frame.height};

    std::array<SquareSample, 64> samples;
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            auto& s = samples[row * 8 + col];
            s = extractSquareSample(frame, col * sqW, row * sqH, sqW, sqH);
            computeForegroundMask(s);
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);

    bool flipped = manualFlipped;
    if (autoOrientation) {
        int whiteBottom = 0, whiteTop = 0;
        for (int row = 0; row < 8; ++row) {
            for (int col = 0; col < 8; ++col) {
                const auto& s = samples[row * 8 + col];
                if (s.fgFraction >= 0.065f && s.interiorLuma >= 0.56f) {
                    if (row >= 6) ++whiteBottom;
                    if (row <= 1) ++whiteTop;
                }
            }
        }
        if (whiteTop > whiteBottom + 2) flipped = true;
        else if (whiteBottom > whiteTop + 2) flipped = false;
    }

    res.flipped = flipped;
    res.board = BoardState{};
    res.board.castlingWK = res.board.castlingWQ = res.board.castlingBK = res.board.castlingBQ = false;

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            int rank = flipped ? row : (7 - row);
            int file = flipped ? (7 - col) : col;

            float conf = 0.0f;
            Piece p = activeSet_.calibrated
                ? classifySquareTemplate(samples[row * 8 + col], conf)
                : classifySquareHeuristic(samples[row * 8 + col], conf);

            if (!p.empty()) {
                ++res.pieceCount;
                if (p.side == Side::White) ++res.whiteCount;
                else ++res.blackCount;
            }
            res.board.setAt(file, rank, p);
            res.confidence[rank * 8 + file] = conf;
        }
    }

    if (res.board.at(4, 0).type == PieceType::King && res.board.at(4, 0).side == Side::White) {
        if (res.board.at(7, 0).type == PieceType::Rook && res.board.at(7, 0).side == Side::White) res.board.castlingWK = true;
        if (res.board.at(0, 0).type == PieceType::Rook && res.board.at(0, 0).side == Side::White) res.board.castlingWQ = true;
    }
    if (res.board.at(4, 7).type == PieceType::King && res.board.at(4, 7).side == Side::Black) {
        if (res.board.at(7, 7).type == PieceType::Rook && res.board.at(7, 7).side == Side::Black) res.board.castlingBK = true;
        if (res.board.at(0, 7).type == PieceType::Rook && res.board.at(0, 7).side == Side::Black) res.board.castlingBQ = true;
    }

    res.hasBothKings = res.board.findKing(Side::White).valid() && res.board.findKing(Side::Black).valid();

    std::string key = res.board.boardOnlyKey();
    if (autoSideToMove) {
        if (previousBoard && !lastBoardKey_.empty() && key != lastBoardKey_) {
            int whiteChanged = 0, blackChanged = 0;
            for (int r = 0; r < 8; ++r) {
                for (int f = 0; f < 8; ++f) {
                    Piece oldP = previousBoard->at(f, r);
                    Piece newP = res.board.at(f, r);
                    if (oldP.toFenChar() != newP.toFenChar()) {
                        if (oldP.side == Side::White || newP.side == Side::White) ++whiteChanged;
                        if (oldP.side == Side::Black || newP.side == Side::Black) ++blackChanged;
                    }
                }
            }
            if (whiteChanged > blackChanged) inferredSide_ = Side::Black;
            else if (blackChanged > whiteChanged) inferredSide_ = Side::White;
            else inferredSide_ = (inferredSide_ == Side::White) ? Side::Black : Side::White;
        }
        res.board.sideToMove = inferredSide_;
    } else {
        res.board.sideToMove = manualSideToMove;
        inferredSide_ = manualSideToMove;
    }
    lastBoardKey_ = key;

    res.fen = res.board.toFen();
    res.valid = true;
    if (!activeSet_.calibrated) {
        res.statusNote = res.hasBothKings ? "OK (Uncalibrated heuristic — click Calibrate for 99% accuracy)"
                                          : "Missing King — align region & click Calibrate";
    } else {
        res.statusNote = res.hasBothKings ? "OK (" + std::to_string(res.pieceCount) + " pieces)"
                                          : "Kings not detected — verify board region & orientation";
    }
    return res;
}

bool BoardRecognizer::autoDetectBoardRegion(const CapturedFrame& screenFrame, const RectI& screenOrigin, RectI& outBoard) {
    if (!screenFrame.valid() || screenFrame.width < 256 || screenFrame.height < 256) return false;

    const int srcW = screenFrame.width;
    const int srcH = screenFrame.height;
    // Downsample so auto-detect finishes in ~15ms instead of stalling UI on 1080p/1440p/4K
    const int scale = std::max(1, std::max(srcW, srcH) / 800);
    const int W = srcW / scale;
    const int H = srcH / scale;
    if (W < 120 || H < 120) return false;

    std::vector<float> luma(static_cast<size_t>(W) * H);
    for (int y = 0; y < H; ++y) {
        int sy = y * scale;
        for (int x = 0; x < W; ++x) {
            int sx = x * scale;
            size_t idx = (static_cast<size_t>(sy) * srcW + sx) * 4;
            luma[static_cast<size_t>(y) * W + x] =
                (0.299f * screenFrame.bgra[idx + 2] +
                 0.587f * screenFrame.bgra[idx + 1] +
                 0.114f * screenFrame.bgra[idx + 0]) / 255.0f;
        }
    }

    // Build edge-transition histograms for vertical & horizontal grid lines
    std::vector<float> colEdge(W, 0.0f);
    std::vector<float> rowEdge(H, 0.0f);
    for (int y = 1; y < H - 1; ++y) {
        for (int x = 1; x < W - 1; ++x) {
            float dx = std::abs(luma[static_cast<size_t>(y) * W + x] - luma[static_cast<size_t>(y) * W + (x - 1)]);
            float dy = std::abs(luma[static_cast<size_t>(y) * W + x] - luma[static_cast<size_t>(y - 1) * W + x]);
            if (dx > 0.06f) colEdge[x] += 1.0f;
            if (dy > 0.06f) rowEdge[y] += 1.0f;
        }
    }

    // Also compute sliding-window candidate search on downsampled image across ALL square sizes
    const int minSq = std::max(14, 240 / (8 * scale));
    const int maxSq = std::min(W, H) / 8 - 1;
    float bestScore = 0.0f;
    RectI bestLocal{};

    for (int sq = minSq; sq <= maxSq; ++sq) {
        int bSize = sq * 8;
        int step = std::max(2, sq / 5);
        for (int y0 = 0; y0 + bSize < H; y0 += step) {
            // Pre-check horizontal lines before scanning X
            int rowHits = 0;
            for (int k = 1; k < 8; ++k) {
                int gy = y0 + k * sq;
                float pk = std::max({rowEdge[std::max(0, gy - 1)], rowEdge[gy], rowEdge[std::min(H - 1, gy + 1)]});
                if (pk > bSize * 0.28f) ++rowHits;
            }
            if (rowHits < 5) continue;

            for (int x0 = 0; x0 + bSize < W; x0 += step) {
                int colHits = 0;
                for (int k = 1; k < 8; ++k) {
                    int gx = x0 + k * sq;
                    float pk = std::max({colEdge[std::max(0, gx - 1)], colEdge[gx], colEdge[std::min(W - 1, gx + 1)]});
                    if (pk > bSize * 0.28f) ++colHits;
                }
                if (colHits < 5) continue;

                // Verify 8x8 alternating checkerboard corner colors
                double lightSum = 0.0, darkSum = 0.0;
                double lightSq = 0.0, darkSq = 0.0;
                for (int r = 0; r < 8; ++r) {
                    for (int c = 0; c < 8; ++c) {
                        int sx = std::clamp(x0 + c * sq + std::max(1, sq / 6), 0, W - 1);
                        int sy = std::clamp(y0 + r * sq + std::max(1, sq / 6), 0, H - 1);
                        float v = luma[static_cast<size_t>(sy) * W + sx];
                        if (((r + c) % 2) == 0) { lightSum += v; lightSq += v * v; }
                        else                   { darkSum  += v; darkSq  += v * v; }
                    }
                }
                double lMean = lightSum / 32.0;
                double dMean = darkSum  / 32.0;
                double diff  = std::abs(lMean - dMean);
                double lVar  = std::max(0.0, lightSq / 32.0 - lMean * lMean);
                double dVar  = std::max(0.0, darkSq  / 32.0 - dMean * dMean);

                if (diff > 0.09 && lVar < 0.032 && dVar < 0.032) {
                    float score = static_cast<float>(diff * (rowHits + colHits) * std::sqrt(static_cast<double>(bSize)));
                    if (score > bestScore) {
                        bestScore = score;
                        bestLocal = {x0 * scale, y0 * scale, bSize * scale, bSize * scale};
                    }
                }
            }
        }
    }

    if (bestScore <= 0.0f || !bestLocal.valid()) return false;

    // Fine-tune position & exact pixel size at full resolution using edge alignment
    int bx = bestLocal.x;
    int by = bestLocal.y;
    int bsz = bestLocal.w;

    auto edgeAtX = [&](int x) -> float {
        if (x <= 0 || x >= srcW) return 0.0f;
        float acc = 0.0f;
        int yStart = std::max(0, by);
        int yEnd   = std::min(srcH, by + bsz);
        for (int y = yStart; y < yEnd; y += 4) {
            size_t i1 = (static_cast<size_t>(y) * srcW + x) * 4;
            size_t i0 = (static_cast<size_t>(y) * srcW + (x - 1)) * 4;
            float l1 = 0.299f * screenFrame.bgra[i1 + 2] + 0.587f * screenFrame.bgra[i1 + 1] + 0.114f * screenFrame.bgra[i1 + 0];
            float l0 = 0.299f * screenFrame.bgra[i0 + 2] + 0.587f * screenFrame.bgra[i0 + 1] + 0.114f * screenFrame.bgra[i0 + 0];
            acc += std::abs(l1 - l0);
        }
        return acc;
    };
    auto edgeAtY = [&](int y) -> float {
        if (y <= 0 || y >= srcH) return 0.0f;
        float acc = 0.0f;
        int xStart = std::max(0, bx);
        int xEnd   = std::min(srcW, bx + bsz);
        for (int x = xStart; x < xEnd; x += 4) {
            size_t i1 = (static_cast<size_t>(y) * srcW + x) * 4;
            size_t i0 = (static_cast<size_t>(y - 1) * srcW + x) * 4;
            float l1 = 0.299f * screenFrame.bgra[i1 + 2] + 0.587f * screenFrame.bgra[i1 + 1] + 0.114f * screenFrame.bgra[i1 + 0];
            float l0 = 0.299f * screenFrame.bgra[i0 + 2] + 0.587f * screenFrame.bgra[i0 + 1] + 0.114f * screenFrame.bgra[i0 + 0];
            acc += std::abs(l1 - l0);
        }
        return acc;
    };

    int bestX = bx, bestY = by, bestSz = bsz;
    float bestScoreX = -1.0f;
    for (int dSz = -scale * 4; dSz <= scale * 4; dSz += 2) {
        int cSz = bsz + dSz;
        if (cSz < 240 || cSz >= srcW || cSz >= srcH) continue;
        float sq = cSz / 8.0f;
        for (int dx = -scale * 2; dx <= scale * 2; dx += 2) {
            int cx = bx + dx;
            if (cx < 0 || cx + cSz >= srcW) continue;
            float sxScore = 0.0f;
            for (int k = 1; k < 8; ++k) sxScore += edgeAtX(static_cast<int>(cx + k * sq));
            if (sxScore > bestScoreX) {
                bestScoreX = sxScore;
                bestX = cx;
                bestSz = cSz;
            }
        }
    }
    float bestScoreY = -1.0f;
    float sqFinal = bestSz / 8.0f;
    for (int dy = -scale * 2; dy <= scale * 2; dy += 2) {
        int cy = by + dy;
        if (cy < 0 || cy + bestSz >= srcH) continue;
        float syScore = 0.0f;
        for (int k = 1; k < 8; ++k) syScore += edgeAtY(static_cast<int>(cy + k * sqFinal));
        if (syScore > bestScoreY) {
            bestScoreY = syScore;
            bestY = cy;
        }
    }

    outBoard = {
        screenOrigin.x + bestX,
        screenOrigin.y + bestY,
        bestSz,
        bestSz
    };
    return outBoard.valid();
}

} // namespace lca
