#include "overlay/OverlayRenderer.hpp"
#include "ui/Theme.hpp"
#include <cmath>
#include <algorithm>
#include <sstream>
#include <iomanip>

namespace lca {

ImVec2 OverlayRenderer::squareCenter(const RectI& board, bool flipped, Square sq) {
    float sqW = board.w / 8.0f;
    float sqH = board.h / 8.0f;
    int col = flipped ? (7 - sq.file) : sq.file;
    int row = flipped ? sq.rank : (7 - sq.rank);
    return ImVec2(board.x + (col + 0.5f) * sqW, board.y + (row + 0.5f) * sqH);
}

void OverlayRenderer::squareBounds(const RectI& board, bool flipped, Square sq, ImVec2& outMin, ImVec2& outMax) {
    float sqW = board.w / 8.0f;
    float sqH = board.h / 8.0f;
    int col = flipped ? (7 - sq.file) : sq.file;
    int row = flipped ? sq.rank : (7 - sq.rank);
    outMin = ImVec2(board.x + col * sqW, board.y + row * sqH);
    outMax = ImVec2(outMin.x + sqW, outMin.y + sqH);
}

static std::string formatOrdinal(int rank1Based) {
    switch (rank1Based) {
        case 1: return "1st";
        case 2: return "2nd";
        case 3: return "3rd";
        default: return std::to_string(rank1Based) + "th";
    }
}

static std::string formatEvalLabel(const PvLine& line, bool includePlus = true) {
    if (line.isMate) {
        return (line.mateIn >= 0 ? "#" : "-#") + std::to_string(std::abs(line.mateIn));
    }
    std::ostringstream oss;
    float pawns = line.scoreCp / 100.0f;
    if (includePlus && pawns > 0.0f) oss << "+";
    oss << std::fixed << std::setprecision(2) << pawns;
    return oss.str();
}

static Color4 evalToColor(const PvLine& line, float alpha) {
    if (line.isMate) {
        return (line.mateIn > 0) ? Color4{0.35f, 0.88f, 0.58f, alpha} : Color4{0.92f, 0.36f, 0.36f, alpha};
    }
    if (line.scoreCp >= 80)  return {0.38f, 0.86f, 0.58f, alpha};
    if (line.scoreCp >= -40) return {0.94f, 0.80f, 0.40f, alpha};
    return {0.92f, 0.38f, 0.38f, alpha};
}

void OverlayRenderer::drawArrow(
    ImDrawList* dl,
    ImVec2 from,
    ImVec2 to,
    bool isKnight,
    bool isPrimaryTop,
    const ArrowSlotStyle& style,
    ImU32 color,
    int numberBadge,
    const std::string& tipLabel,
    bool outline,
    bool whiteGlow,
    float glowStrength,
    int evalTipStyle,
    float alphaScale) {

    float dx = to.x - from.x;
    float dy = to.y - from.y;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 4.0f) return;

    float ux = dx / len;
    float uy = dy / len;
    float px = -uy;
    float py =  ux;

    float headLen = style.headSize;
    float headW   = style.headSize * 0.66f;
    float thick   = style.thickness;

    ImVec2 shaftEnd(to.x - ux * headLen * 0.72f, to.y - uy * headLen * 0.72f);
    ImU32 outlineCol = IM_COL32(14, 14, 18, static_cast<int>(218 * alphaScale));
    ImVec4 glowTint(0.95f, 0.96f, 1.0f, 1.0f);
    float arrowGlow = (whiteGlow && isPrimaryTop) ? (glowStrength * alphaScale * 0.70f) : 0.0f;

    if (isKnight && style.curveKnight) {
        ImVec2 ctrl(
            (from.x + shaftEnd.x) * 0.5f + px * (len * 0.28f),
            (from.y + shaftEnd.y) * 0.5f + py * (len * 0.28f));

        constexpr int kSegs = 24;
        std::vector<ImVec2> pts;
        pts.reserve(kSegs + 1);
        for (int i = 0; i <= kSegs; ++i) {
            float t = static_cast<float>(i) / kSegs;
            float inv = 1.0f - t;
            pts.push_back(ImVec2(
                inv * inv * from.x + 2 * inv * t * ctrl.x + t * t * shaftEnd.x,
                inv * inv * from.y + 2 * inv * t * ctrl.y + t * t * shaftEnd.y));
        }
        if (arrowGlow > 0.02f && style.lineStyle != 1) {
            dl->AddPolyline(pts.data(), static_cast<int>(pts.size()),
                            ImGui::ColorConvertFloat4ToU32(ImVec4(glowTint.x, glowTint.y, glowTint.z, 0.09f * arrowGlow)), 0, thick + 10.0f);
            dl->AddPolyline(pts.data(), static_cast<int>(pts.size()),
                            ImGui::ColorConvertFloat4ToU32(ImVec4(glowTint.x, glowTint.y, glowTint.z, 0.16f * arrowGlow)), 0, thick + 5.0f);
        }
        if (style.lineStyle == 1) {
            for (int i = 0; i + 1 <= kSegs; i += 2) {
                if (outline) dl->AddLine(pts[i], pts[i + 1], outlineCol, thick + 2.6f);
                dl->AddLine(pts[i], pts[i + 1], color, thick);
            }
        } else {
            if (outline) dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), outlineCol, 0, thick + 2.6f);
            dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), color, 0, thick);
        }

        float tdx = shaftEnd.x - ctrl.x;
        float tdy = shaftEnd.y - ctrl.y;
        float tlen = std::sqrt(tdx * tdx + tdy * tdy);
        if (tlen > 1.0f) {
            ux = tdx / tlen;
            uy = tdy / tlen;
            px = -uy;
            py =  ux;
        }
    } else {
        if (style.lineStyle == 1) {
            float dash = 12.0f, gap = 7.0f;
            float d = 0.0f;
            float total = std::sqrt((shaftEnd.x - from.x) * (shaftEnd.x - from.x) + (shaftEnd.y - from.y) * (shaftEnd.y - from.y));
            while (d < total) {
                float d2 = std::min(d + dash, total);
                ImVec2 a(from.x + ux * d, from.y + uy * d);
                ImVec2 b(from.x + ux * d2, from.y + uy * d2);
                if (outline) dl->AddLine(a, b, outlineCol, thick + 2.6f);
                dl->AddLine(a, b, color, thick);
                d += dash + gap;
            }
        } else if (style.lineStyle == 2) {
            float halfStart = thick * 0.28f;
            float halfEnd   = thick * 0.62f;
            ImVec2 quad[4] = {
                ImVec2(from.x + px * halfStart, from.y + py * halfStart),
                ImVec2(from.x - px * halfStart, from.y - py * halfStart),
                ImVec2(shaftEnd.x - px * halfEnd, shaftEnd.y - py * halfEnd),
                ImVec2(shaftEnd.x + px * halfEnd, shaftEnd.y + py * halfEnd)
            };
            dl->AddQuadFilled(quad[0], quad[1], quad[2], quad[3], color);
        } else {
            if (arrowGlow > 0.02f) {
                ui::drawSoftGlowLine(dl, from, shaftEnd, thick, glowTint, arrowGlow);
            }
            if (outline) dl->AddLine(from, shaftEnd, outlineCol, thick + 2.6f);
            dl->AddLine(from, shaftEnd, color, thick);
        }
    }

    // Arrow head
    ImVec2 tip = to;
    ImVec2 baseL(to.x - ux * headLen + px * headW, to.y - uy * headLen + py * headW);
    ImVec2 baseR(to.x - ux * headLen - px * headW, to.y - uy * headLen - py * headW);
    if (style.headStyle == 0) {
        if (arrowGlow > 0.02f) {
            ui::drawSoftGlowCircle(dl, ImVec2(to.x - ux * headLen * 0.4f, to.y - uy * headLen * 0.4f),
                                   headW * 0.72f, glowTint, arrowGlow * 0.65f);
        }
        if (outline) dl->AddTriangle(tip, baseL, baseR, outlineCol, 2.4f);
        dl->AddTriangleFilled(tip, baseL, baseR, color);
    } else if (style.headStyle == 1) {
        ImVec2 notch(to.x - ux * headLen * 0.6f, to.y - uy * headLen * 0.6f);
        dl->AddQuadFilled(tip, baseL, notch, baseR, color);
    } else {
        dl->AddLine(baseL, tip, color, std::max(2.0f, thick * 0.55f));
        dl->AddLine(baseR, tip, color, std::max(2.0f, thick * 0.55f));
    }

    // Optional ordinal pill badge ("1st", "2nd", "3rd")
    if (numberBadge > 0) {
        std::string ordStr = formatOrdinal(numberBadge);
        ImVec2 ts = ImGui::CalcTextSize(ordStr.c_str());
        float padX = 7.0f, padY = 2.5f;
        float bw = ts.x + padX * 2.0f;
        float bh = ts.y + padY * 2.0f;
        ImVec2 bMin(from.x - bw * 0.5f, from.y - bh * 0.5f);
        ImVec2 bMax(bMin.x + bw, bMin.y + bh);
        if (arrowGlow > 0.02f) {
            ui::drawSoftGlowRect(dl, bMin, bMax, bh * 0.5f, glowTint, arrowGlow * 0.85f);
        }
        ImU32 bg = isPrimaryTop
            ? IM_COL32(246, 246, 250, static_cast<int>(242 * alphaScale))
            : IM_COL32(18, 18, 22, static_cast<int>(232 * alphaScale));
        ImU32 fg = isPrimaryTop
            ? IM_COL32(16, 16, 20, static_cast<int>(255 * alphaScale))
            : IM_COL32(236, 236, 242, static_cast<int>(255 * alphaScale));
        ImU32 bd = isPrimaryTop
            ? IM_COL32(18, 18, 22, static_cast<int>(220 * alphaScale))
            : color;
        dl->AddRectFilled(bMin, bMax, bg, bh * 0.5f);
        dl->AddRect(bMin, bMax, bd, bh * 0.5f, 0, 1.3f);
        dl->AddText(ImVec2(bMin.x + padX, bMin.y + padY), fg, ordStr.c_str());
    }

    // Optional eval pill at tip
    if (!tipLabel.empty()) {
        ImVec2 ts = ImGui::CalcTextSize(tipLabel.c_str());
        if (evalTipStyle == 1) {
            float padX = 7.5f, padY = 2.5f;
            float pillW = ts.x + padX * 2.0f;
            float pillH = ts.y + padY * 2.0f;
            ImVec2 pMin(tip.x + 10.0f, tip.y - pillH - 4.0f);
            ImVec2 pMax(pMin.x + pillW, pMin.y + pillH);
            if (arrowGlow > 0.02f) {
                ui::drawSoftGlowRect(dl, pMin, pMax, pillH * 0.5f, glowTint, arrowGlow * 0.70f);
            }
            ImU32 pillBg = IM_COL32(244, 244, 248, static_cast<int>(242 * alphaScale));
            ImU32 pillBd = IM_COL32(20, 20, 26, static_cast<int>(220 * alphaScale));
            ImU32 pillFg = IM_COL32(16, 16, 20, static_cast<int>(255 * alphaScale));
            dl->AddRectFilled(pMin, pMax, pillBg, pillH * 0.5f);
            dl->AddRect(pMin, pMax, pillBd, pillH * 0.5f, 0, 1.2f);
            dl->AddText(ImVec2(pMin.x + padX, pMin.y + padY), pillFg, tipLabel.c_str());
        } else {
            ImVec2 boxMin(tip.x + 10.0f, tip.y - ts.y * 0.5f - 3.5f);
            ImVec2 boxMax(boxMin.x + ts.x + 12.0f, boxMin.y + ts.y + 7.0f);
            if (arrowGlow > 0.02f) {
                ui::drawSoftGlowRect(dl, boxMin, boxMax, 6.0f, glowTint, arrowGlow * 0.65f);
            }
            ImU32 bg = IM_COL32(14, 14, 18, static_cast<int>(228 * alphaScale));
            ImU32 fg = IM_COL32(242, 242, 246, static_cast<int>(255 * alphaScale));
            dl->AddRectFilled(boxMin, boxMax, bg, 6.0f);
            dl->AddRect(boxMin, boxMax, color, 6.0f, 0, 1.2f);
            dl->AddText(ImVec2(boxMin.x + 6.0f, boxMin.y + 3.5f), fg, tipLabel.c_str());
        }
    }
}

void OverlayRenderer::drawEvalBar(
    ImDrawList* dl,
    const RectI& board,
    bool boardFlipped,
    const EngineSnapshot& snap,
    const VisualConfig& vis,
    float dt,
    float alphaScale) {

    const auto& srcLines = (!committedLines_.empty()) ? committedLines_ : snap.lines;
    float targetFrac = 0.5f;
    std::string evalTxt = "0.0";
    bool isMate = false;
    bool whiteWinning = true;

    if (!srcLines.empty()) {
        const auto& top = srcLines[0];
        if (top.isMate) {
            isMate = true;
            whiteWinning = (top.mateIn >= 0);
            targetFrac = whiteWinning ? 1.0f : 0.0f;
            evalTxt = "M" + std::to_string(std::abs(top.mateIn));
        } else {
            float pawns = top.scoreCp / 100.0f;
            whiteWinning = (pawns >= 0.0f);
            targetFrac = 1.0f / (1.0f + std::exp(-0.42f * pawns));
            targetFrac = std::clamp(targetFrac, 0.04f, 0.96f);
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(1) << std::abs(pawns);
            evalTxt = oss.str();
        }
    }

    float lerpK = 1.0f - std::exp(-9.0f * std::clamp(dt, 0.001f, 0.05f));
    animEvalFrac_ += (targetFrac - animEvalFrac_) * lerpK;

    float w = std::max(14.0f, vis.evalBarWidth);
    bool vertical = (vis.evalBarPosition == 0 || vis.evalBarPosition == 1);
    ImVec2 bMin, bMax;
    if (vis.evalBarPosition == 0) {
        bMin = ImVec2(board.x - w - 12.0f + vis.evalBarOffset.x, board.y + vis.evalBarOffset.y);
        bMax = ImVec2(bMin.x + w, bMin.y + board.h);
    } else if (vis.evalBarPosition == 1) {
        bMin = ImVec2(board.x + board.w + 12.0f + vis.evalBarOffset.x, board.y + vis.evalBarOffset.y);
        bMax = ImVec2(bMin.x + w, bMin.y + board.h);
    } else if (vis.evalBarPosition == 2) {
        bMin = ImVec2(board.x + vis.evalBarOffset.x, board.y - w - 12.0f + vis.evalBarOffset.y);
        bMax = ImVec2(bMin.x + board.w, bMin.y + w);
    } else {
        bMin = ImVec2(board.x + vis.evalBarOffset.x, board.y + board.h + 12.0f + vis.evalBarOffset.y);
        bMax = ImVec2(bMin.x + board.w, bMin.y + w);
    }

    float round = 7.0f;
    float barAlpha = std::max(0.75f, alphaScale);
    int a255 = static_cast<int>(240 * barAlpha);
    ImVec4 glowCol(0.95f, 0.96f, 1.0f, 1.0f);
    float glowAmt = vis.whiteGlowEnabled ? (vis.glowIntensity * (isMate ? 1.1f : 0.65f)) : 0.0f;

    // Soft white outer glass glow
    if (glowAmt > 0.02f) {
        ui::drawSoftGlowRect(dl, bMin, bMax, round, glowCol, glowAmt);
    }

    ImU32 darkCol   = IM_COL32(18, 18, 22, a255);
    ImU32 lightCol  = (vis.theme == ThemeVariant::Christmas)
        ? IM_COL32(236, 246, 244, a255)
        : IM_COL32(244, 244, 248, a255);
    ImU32 borderCol = IM_COL32(255, 255, 255, static_cast<int>(58 * barAlpha));

    // Track base
    dl->AddRectFilled(bMin, bMax, darkCol, round);

    bool flip = vis.evalBarFlipWithBoard && boardFlipped;
    if (vertical) {
        float h = bMax.y - bMin.y;
        float fillH = std::max(0.0f, std::min(h, h * animEvalFrac_));
        if (!flip) {
            float splitY = bMax.y - fillH;
            if (fillH > 2.0f) {
                dl->AddRectFilled(ImVec2(bMin.x + 1.0f, splitY), ImVec2(bMax.x - 1.0f, bMax.y - 1.0f), lightCol, round - 1.0f);
            }
            // Crisp glowing split line
            if (glowAmt > 0.02f) {
                ui::drawSoftGlowLine(dl, ImVec2(bMin.x + 2.0f, splitY), ImVec2(bMax.x - 2.0f, splitY), 2.0f, glowCol, glowAmt * 0.9f);
            }
            dl->AddLine(ImVec2(bMin.x + 1.0f, splitY), ImVec2(bMax.x - 1.0f, splitY), IM_COL32(255, 255, 255, 220), 1.5f);
        } else {
            float splitY = bMin.y + fillH;
            if (fillH > 2.0f) {
                dl->AddRectFilled(ImVec2(bMin.x + 1.0f, bMin.y + 1.0f), ImVec2(bMax.x - 1.0f, splitY), lightCol, round - 1.0f);
            }
            if (glowAmt > 0.02f) {
                ui::drawSoftGlowLine(dl, ImVec2(bMin.x + 2.0f, splitY), ImVec2(bMax.x - 2.0f, splitY), 2.0f, glowCol, glowAmt * 0.9f);
            }
            dl->AddLine(ImVec2(bMin.x + 1.0f, splitY), ImVec2(bMax.x - 1.0f, splitY), IM_COL32(255, 255, 255, 220), 1.5f);
        }

        // Pro Glass tick marks
        if (vis.evalBarStyle == 1) {
            for (int i = 1; i < 8; ++i) {
                float ty = bMin.y + (h * i) / 8.0f;
                bool isCenter = (i == 4);
                float tickLen = isCenter ? (w * 0.42f) : (w * 0.22f);
                ImU32 tc = isCenter ? IM_COL32(140, 142, 152, 175) : IM_COL32(120, 122, 134, 85);
                dl->AddLine(ImVec2(bMin.x + 2.0f, ty), ImVec2(bMin.x + 2.0f + tickLen, ty), tc, isCenter ? 1.5f : 1.0f);
            }
        }

        // Subtle animated shimmer while searching
        if (snap.searching) {
            shimmerTime_ += dt * 1.6f;
            float sNorm = std::fmod(shimmerTime_, 1.0f);
            float sy = bMin.y + h * sNorm;
            dl->AddLine(ImVec2(bMax.x - 2.0f, std::max(bMin.y + 4.0f, sy - 18.0f)),
                        ImVec2(bMax.x - 2.0f, std::min(bMax.y - 4.0f, sy + 18.0f)),
                        IM_COL32(255, 255, 255, 190), 2.0f);
        }

        // Crisp adaptive score label anchored on winning side
        ImVec2 ts = ImGui::CalcTextSize(evalTxt.c_str());
        bool placeBottom = (whiteWinning && !flip) || (!whiteWinning && flip);
        float textY = placeBottom ? (bMax.y - ts.y - 7.0f) : (bMin.y + 7.0f);
        ImU32 textCol = whiteWinning
            ? IM_COL32(16, 16, 20, 255)
            : IM_COL32(244, 244, 248, 255);
        dl->AddText(ImVec2(bMin.x + (w - ts.x) * 0.5f, textY), textCol, evalTxt.c_str());
    } else {
        float totalW = bMax.x - bMin.x;
        float fillW = std::max(0.0f, std::min(totalW, totalW * animEvalFrac_));
        if (fillW > 2.0f) {
            dl->AddRectFilled(ImVec2(bMin.x + 1.0f, bMin.y + 1.0f), ImVec2(bMin.x + fillW, bMax.y - 1.0f), lightCol, round - 1.0f);
        }
        dl->AddLine(ImVec2(bMin.x + totalW * 0.5f, bMin.y + 2.0f), ImVec2(bMin.x + totalW * 0.5f, bMax.y - 2.0f),
                    IM_COL32(140, 142, 152, 175), 1.5f);
        ImVec2 ts = ImGui::CalcTextSize(evalTxt.c_str());
        ImU32 textCol = whiteWinning ? IM_COL32(16, 16, 20, 255) : IM_COL32(244, 244, 248, 255);
        float textX = whiteWinning ? (bMin.x + 8.0f) : (bMax.x - ts.x - 8.0f);
        dl->AddText(ImVec2(textX, bMin.y + (w - ts.y) * 0.5f), textCol, evalTxt.c_str());
    }

    dl->AddRect(bMin, bMax, borderCol, round, 0, 1.0f);
}

void OverlayRenderer::drawPvHud(
    ImDrawList* dl,
    const RectI& board,
    const EngineSnapshot& primary,
    const EngineSnapshot& secondary,
    bool comparisonMode,
    const VisualConfig& vis,
    float alphaScale) {

    const auto& srcLines = (!committedLines_.empty()) ? committedLines_ : primary.lines;
    if (srcLines.empty() && (!comparisonMode || secondary.lines.empty())) return;

    ImVec2 pos(board.x + vis.pvHudOffset.x, board.y + board.h + 12.0f + vis.pvHudOffset.y);
    float panelW = static_cast<float>(board.w);
    int linesCount = std::min<int>(vis.pvLinesShown, static_cast<int>(srcLines.size()));
    float headerH = 22.0f;
    float lineH = vis.pvFontSize + 7.0f;
    float panelH = headerH + 10.0f + std::max(1, linesCount) * lineH + (comparisonMode && !secondary.lines.empty() ? lineH + 4.0f : 0.0f);
    ImVec2 pMax(pos.x + panelW, pos.y + panelH);

    if (vis.whiteGlowEnabled) {
        ui::drawSoftGlowRect(dl, pos, pMax, 9.0f, ImVec4(0.95f, 0.96f, 1.0f, 1.0f), vis.glowIntensity * 0.50f * alphaScale);
    }

    ImU32 bg = IM_COL32(10, 10, 14, static_cast<int>(224 * alphaScale));
    ImU32 bd = IM_COL32(255, 255, 255, static_cast<int>(44 * alphaScale));
    ImU32 fg = IM_COL32(236, 236, 242, static_cast<int>(255 * alphaScale));
    ImU32 dim = IM_COL32(138, 140, 152, static_cast<int>(230 * alphaScale));
    ImU32 whiteAcc = IM_COL32(248, 248, 252, static_cast<int>(255 * alphaScale));

    dl->AddRectFilled(pos, pMax, bg, 9.0f);
    dl->AddRect(pos, pMax, bd, 9.0f, 0, 1.0f);
    // Frosted top specular line
    dl->AddLine(ImVec2(pos.x + 12.0f, pos.y + 0.5f), ImVec2(pMax.x - 12.0f, pos.y + 0.5f),
                IM_COL32(255, 255, 255, static_cast<int>(38 * alphaScale)), 1.0f);

    // Header row: engine name + depth / nps status
    std::string engName = primary.engineName.empty() ? "Engine" : primary.engineName;
    dl->AddText(nullptr, 12.5f, ImVec2(pos.x + 12.0f, pos.y + 5.0f), dim, engName.c_str());

    std::ostringstream stat;
    stat << (primary.searching ? "ANALYZING  " : "READY  ")
         << "d" << primary.depth << "  "
         << (primary.nps / 1000) << "k nps";
    std::string statStr = stat.str();
    ImVec2 ss = ImGui::CalcTextSize(statStr.c_str());
    dl->AddText(nullptr, 12.0f, ImVec2(pMax.x - ss.x - 10.0f, pos.y + 5.0f), dim, statStr.c_str());

    dl->AddLine(ImVec2(pos.x + 10.0f, pos.y + headerH), ImVec2(pMax.x - 10.0f, pos.y + headerH),
                IM_COL32(255, 255, 255, static_cast<int>(20 * alphaScale)), 1.0f);

    float y = pos.y + headerH + 6.0f;
    for (int i = 0; i < linesCount; ++i) {
        const auto& l = srcLines[i];
        std::string evalStr = formatEvalLabel(l);
        ImVec2 eMin(pos.x + 10.0f, y);
        ImVec2 eMax(eMin.x + 54.0f, y + lineH - 4.0f);
        ImU32 eBg = (i == 0)
            ? IM_COL32(244, 244, 248, static_cast<int>(232 * alphaScale))
            : IM_COL32(28, 28, 36, static_cast<int>(220 * alphaScale));
        ImU32 eFg = (i == 0)
            ? IM_COL32(14, 14, 18, static_cast<int>(255 * alphaScale))
            : fg;
        dl->AddRectFilled(eMin, eMax, eBg, 4.0f);
        ImVec2 es = ImGui::CalcTextSize(evalStr.c_str());
        dl->AddText(nullptr, 12.5f, ImVec2(eMin.x + (54.0f - es.x) * 0.5f, y + 1.5f), eFg, evalStr.c_str());

        std::string lineStr;
        const auto& moves = (vis.pvUseSan && !l.movesSan.empty()) ? l.movesSan : l.movesUci;
        int mCount = std::min<int>(vis.pvMaxMoves, static_cast<int>(moves.size()));
        for (int m = 0; m < mCount; ++m) {
            lineStr += moves[m] + " ";
        }
        dl->AddText(nullptr, vis.pvFontSize, ImVec2(eMax.x + 10.0f, y + 0.5f), (i == 0 ? whiteAcc : fg), lineStr.c_str());
        y += lineH;
    }

    if (comparisonMode && !secondary.lines.empty()) {
        const auto& l = secondary.lines[0];
        std::string lineStr = "[" + secondary.engineName + "] " + formatEvalLabel(l) + "  ";
        const auto& moves = (vis.pvUseSan && !l.movesSan.empty()) ? l.movesSan : l.movesUci;
        int mCount = std::min<int>(vis.pvMaxMoves, static_cast<int>(moves.size()));
        for (int m = 0; m < mCount; ++m) lineStr += moves[m] + " ";
        dl->AddText(nullptr, vis.pvFontSize, ImVec2(pos.x + 12.0f, y + 1.0f),
                    IM_COL32(114, 218, 166, static_cast<int>(245 * alphaScale)), lineStr.c_str());
    }
}

void OverlayRenderer::render(
    ImDrawList* dl,
    const RectI& boardRegion,
    bool boardFlipped,
    const EngineSnapshot& primary,
    const EngineSnapshot& secondary,
    bool comparisonMode,
    bool infiniteMode,
    const PositionalReport& report,
    const VisualConfig& vis,
    const AnalysisConfig& ana,
    bool analysisActive,
    bool overlayVisible,
    bool puzzleRevealed,
    float dt) {

    if (!overlayVisible || !boardRegion.valid() || !dl) return;

    if (primary.currentFen != lastPosKey_) {
        lastPosKey_ = primary.currentFen;
        fadeTimer_ = 0.0f;
        lastCommittedDepth_ = 0;
        committedLines_.clear();
        committedBestMove_.clear();
        committedPonderMove_.clear();
        committedThreatMove_.clear();
        committedSecLines_.clear();
        for (auto& a : animSlots_) {
            a.initialized = false;
            a.curAlpha = 0.0f;
        }
    }

    // Commit arrows when depth analysis completes; in infinite mode update cleanly every 2 depths after d10
    bool searchFinishedCommit = (!primary.searching && !primary.lines.empty() && committedLines_.empty());
    bool infiniteCommit = (infiniteMode && primary.searching && !primary.lines.empty() &&
                           primary.depth >= 10 && primary.depth >= lastCommittedDepth_ + 2);
    if (searchFinishedCommit || infiniteCommit) {
        committedLines_ = primary.lines;
        committedBestMove_ = primary.bestMoveUci;
        committedPonderMove_ = primary.ponderMoveUci;
        committedThreatMove_ = primary.threatMoveUci;
        lastCommittedDepth_ = primary.depth;
        if (searchFinishedCommit) fadeTimer_ = 0.0f;
    }
    if (comparisonMode && !secondary.searching && !secondary.lines.empty() && committedSecLines_.empty()) {
        committedSecLines_ = secondary.lines;
    }

    fadeTimer_ += std::clamp(dt, 0.0f, 0.05f);
    float fadeAlpha = (vis.arrowFadeSec > 0.01f) ? std::clamp(fadeTimer_ / vis.arrowFadeSec, 0.0f, 1.0f) : 1.0f;
    // Ease-out cubic fade
    float alphaScale = 1.0f - (1.0f - fadeAlpha) * (1.0f - fadeAlpha) * (1.0f - fadeAlpha);

    // 1. Optional Board Border (OFF by default — white/accent instead of harsh blue)
    if (vis.showBoardBorder) {
        ImVec2 rMin(static_cast<float>(boardRegion.x), static_cast<float>(boardRegion.y));
        ImVec2 rMax(rMin.x + boardRegion.w, rMin.y + boardRegion.h);
        if (vis.whiteGlowEnabled) {
            ui::drawSoftGlowRect(dl, rMin, rMax, 4.0f, ImVec4(0.95f, 0.96f, 1.0f, 1.0f), vis.glowIntensity * 0.45f);
        }
        dl->AddRect(rMin, rMax, vis.accentColor.toImU32(0.55f), 4.0f, 0, 1.4f);
    }

    // 2. Coordinates overlay
    if (vis.showCoordinates) {
        float sqW = boardRegion.w / 8.0f;
        float sqH = boardRegion.h / 8.0f;
        ImU32 coordCol = IM_COL32(236, 236, 242, 165);
        for (int i = 0; i < 8; ++i) {
            char fileCh = static_cast<char>(boardFlipped ? ('h' - i) : ('a' + i));
            char rankCh = static_cast<char>(boardFlipped ? ('1' + i) : ('8' - i));
            char fBuf[2] = {fileCh, 0};
            char rBuf[2] = {rankCh, 0};
            dl->AddText(ImVec2(boardRegion.x + i * sqW + 4.0f, boardRegion.y + boardRegion.h - 17.0f), coordCol, fBuf);
            dl->AddText(ImVec2(boardRegion.x + 4.0f, boardRegion.y + i * sqH + 3.0f), coordCol, rBuf);
        }
    }

    // 3. Attacked / Hanging / Pawn highlights
    if (vis.highlightAttacked) {
        for (const auto& sq : report.attackedByBlack) {
            ImVec2 mn, mx;
            squareBounds(boardRegion, boardFlipped, sq, mn, mx);
            dl->AddRectFilled(mn, mx, IM_COL32(235, 95, 95, 36));
        }
    }
    if (vis.highlightHanging) {
        for (const auto& tm : report.tactics) {
            if (tm.type == TacticalMotif::Type::Hanging) {
                ImVec2 mn, mx;
                squareBounds(boardRegion, boardFlipped, tm.primarySq, mn, mx);
                dl->AddRect(mn, mx, IM_COL32(255, 110, 90, 210), 0.0f, 0, 2.2f);
            }
        }
    }
    if (ana.pawnHighlightSquares && ana.pawnStructureEnabled) {
        auto markPawns = [&](const std::vector<Square>& sqs, ImU32 col) {
            for (const auto& sq : sqs) {
                ImVec2 mn, mx;
                squareBounds(boardRegion, boardFlipped, sq, mn, mx);
                dl->AddRect(mn, mx, col, 0.0f, 0, 1.8f);
            }
        };
        markPawns(report.pawns.passedWhite, IM_COL32(114, 213, 163, 190));
        markPawns(report.pawns.passedBlack, IM_COL32(114, 213, 163, 190));
        markPawns(report.pawns.isolatedWhite, IM_COL32(240, 198, 116, 170));
        markPawns(report.pawns.isolatedBlack, IM_COL32(240, 198, 116, 170));
    }

    if (!analysisActive) return;

    // Eval Bar stays live & smooth even while waiting for final arrows
    if (!vis.arrowsOnlyMode && vis.evalBarEnabled) {
        drawEvalBar(dl, boardRegion, boardFlipped, primary, vis, dt, 1.0f);
    }

    if (ana.puzzleMode && !puzzleRevealed) return;

    // 4. Optional From/To square highlight
    if (vis.highlightFromTo && !committedBestMove_.empty()) {
        ChessMove bm = ChessMove::fromUci(committedBestMove_);
        if (bm.valid()) {
            ImU32 hc = vis.highlightColor.toImU32(vis.highlightOpacity * alphaScale / std::max(0.01f, vis.highlightColor.a));
            for (Square s : {bm.from, bm.to}) {
                ImVec2 mn, mx;
                squareBounds(boardRegion, boardFlipped, s, mn, mx);
                if (vis.highlightFill) dl->AddRectFilled(mn, mx, hc);
                else dl->AddRect(mn, mx, vis.highlightColor.toImU32(alphaScale), 0.0f, 0, 2.2f);
            }
        }
    }

    // 5. Primary Engine Arrows (1..arrowCount) with smooth fluid interpolation & optional white glow
    int maxArrows = std::min<int>(vis.arrowCount, static_cast<int>(committedLines_.size()));
    float smoothK = 1.0f - std::exp(-16.0f * std::clamp(dt, 0.001f, 0.05f));

    for (int i = maxArrows - 1; i >= 0; --i) {
        const auto& line = committedLines_[i];
        if (line.movesUci.empty()) continue;
        ChessMove m = ChessMove::fromUci(line.movesUci[0]);
        if (!m.valid()) continue;

        const ArrowSlotStyle& slot = vis.arrows[std::min(i, 7)];
        Color4 col = slot.color;
        if (vis.colorMode == 1) {
            col = evalToColor(line, slot.opacity);
        } else if (vis.colorMode == 2) {
            col = vis.accentColor;
            col.a = slot.opacity;
        } else {
            col.a = slot.opacity;
        }

        bool isKnight = (std::abs(m.to.file - m.from.file) == 1 && std::abs(m.to.rank - m.from.rank) == 2) ||
                        (std::abs(m.to.file - m.from.file) == 2 && std::abs(m.to.rank - m.from.rank) == 1);

        ImVec2 targetFrom = squareCenter(boardRegion, boardFlipped, m.from);
        ImVec2 targetTo   = squareCenter(boardRegion, boardFlipped, m.to);

        auto& anim = animSlots_[std::min(i, 7)];
        if (!anim.initialized) {
            anim.curFrom = targetFrom;
            anim.curTo = targetTo;
            anim.curAlpha = 0.0f;
            anim.initialized = true;
        } else {
            anim.curFrom.x += (targetFrom.x - anim.curFrom.x) * smoothK;
            anim.curFrom.y += (targetFrom.y - anim.curFrom.y) * smoothK;
            anim.curTo.x   += (targetTo.x - anim.curTo.x) * smoothK;
            anim.curTo.y   += (targetTo.y - anim.curTo.y) * smoothK;
        }
        anim.curAlpha += (alphaScale - anim.curAlpha) * smoothK;

        std::string tipTxt = vis.showEvalAtTip ? formatEvalLabel(line, vis.evalTipStyle == 0) : "";

        drawArrow(dl, anim.curFrom, anim.curTo, isKnight, (i == 0), slot, col.toImU32(anim.curAlpha),
                  vis.showArrowNumbers ? (i + 1) : 0, tipTxt,
                  vis.arrowOutline, vis.arrowGlow && vis.whiteGlowEnabled, vis.glowIntensity,
                  vis.evalTipStyle, anim.curAlpha);
    }
    for (int i = maxArrows; i < 8; ++i) {
        animSlots_[i].initialized = false;
    }

    // 6. Secondary Engine top move
    if (comparisonMode && !committedSecLines_.empty() && !committedSecLines_[0].movesUci.empty()) {
        ChessMove m = ChessMove::fromUci(committedSecLines_[0].movesUci[0]);
        if (m.valid()) {
            ArrowSlotStyle secStyle = vis.arrows[1];
            Color4 secCol = Color4::fromHex(0x72D5A3, 0.88f);
            bool isKnight = (std::abs(m.to.file - m.from.file) == 1 && std::abs(m.to.rank - m.from.rank) == 2) ||
                            (std::abs(m.to.file - m.from.file) == 2 && std::abs(m.to.rank - m.from.rank) == 1);
            drawArrow(dl, squareCenter(boardRegion, boardFlipped, m.from),
                      squareCenter(boardRegion, boardFlipped, m.to),
                      isKnight, false, secStyle, secCol.toImU32(alphaScale), 0,
                      vis.showEvalAtTip ? formatEvalLabel(committedSecLines_[0], vis.evalTipStyle == 0) : "",
                      vis.arrowOutline, false, 0.0f, vis.evalTipStyle, alphaScale);
        }
    }

    // 7. Premove arrow
    if (vis.showPremoveArrow && !committedPonderMove_.empty()) {
        ChessMove pm = ChessMove::fromUci(committedPonderMove_);
        if (pm.valid()) {
            Color4 pc = vis.premoveStyle.color;
            pc.a = vis.premoveStyle.opacity * 0.65f;
            bool isKnight = (std::abs(pm.to.file - pm.from.file) == 1 && std::abs(pm.to.rank - pm.from.rank) == 2) ||
                            (std::abs(pm.to.file - pm.from.file) == 2 && std::abs(pm.to.rank - pm.from.rank) == 1);
            drawArrow(dl, squareCenter(boardRegion, boardFlipped, pm.from),
                      squareCenter(boardRegion, boardFlipped, pm.to),
                      isKnight, false, vis.premoveStyle, pc.toImU32(alphaScale), 0, "", false, false, 0.0f, 0, alphaScale);
        }
    }

    // 8. Threat arrow
    if (vis.showThreatArrow && !committedThreatMove_.empty()) {
        ChessMove tm = ChessMove::fromUci(committedThreatMove_);
        if (tm.valid()) {
            ArrowSlotStyle tStyle = vis.arrows[0];
            tStyle.thickness = 6.0f;
            drawArrow(dl, squareCenter(boardRegion, boardFlipped, tm.from),
                      squareCenter(boardRegion, boardFlipped, tm.to),
                      false, false, tStyle, vis.threatColor.toImU32(alphaScale), 0, "Threat",
                      vis.arrowOutline, false, 0.0f, vis.evalTipStyle, alphaScale);
        }
    }

    if (vis.arrowsOnlyMode) return;

    // 9. Mate-in-N Banner
    const auto& srcLines = (!committedLines_.empty()) ? committedLines_ : primary.lines;
    if (ana.mateBannerEnabled && !srcLines.empty() && srcLines[0].isMate) {
        int mIn = std::abs(srcLines[0].mateIn);
        if (mIn > 0 && mIn <= ana.mateSearchCap) {
            std::string banner = (srcLines[0].mateIn > 0 ? "MATE IN " : "MATED IN ") + std::to_string(mIn);
            ImVec2 ts = ImGui::CalcTextSize(banner.c_str());
            ImVec2 bMin(boardRegion.x + (boardRegion.w - ts.x) * 0.5f - 14.0f, boardRegion.y - 34.0f);
            ImVec2 bMax(bMin.x + ts.x + 28.0f, bMin.y + 26.0f);
            if (vis.whiteGlowEnabled) {
                ui::drawSoftGlowRect(dl, bMin, bMax, 13.0f, ImVec4(0.95f, 0.96f, 1.0f, 1.0f), vis.glowIntensity * 0.9f);
            }
            dl->AddRectFilled(bMin, bMax, IM_COL32(14, 14, 18, 240), 13.0f);
            dl->AddRect(bMin, bMax, IM_COL32(246, 246, 250, 220), 13.0f, 0, 1.2f);
            dl->AddText(ImVec2(bMin.x + 14.0f, bMin.y + 5.0f), IM_COL32(248, 248, 252, 255), banner.c_str());
        }
    }

    // 10. PV HUD
    if (vis.pvHudEnabled) {
        drawPvHud(dl, boardRegion, primary, secondary, comparisonMode, vis, alphaScale);
    }
}

} // namespace lca
