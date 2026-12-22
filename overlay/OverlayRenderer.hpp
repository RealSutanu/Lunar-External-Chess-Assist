#pragma once

#include "config/Config.hpp"
#include "analysis/Analyzer.hpp"
#include "core/Types.hpp"
#include <imgui.h>
#include <array>
#include <string>
#include <vector>

namespace lca {

class OverlayRenderer {
public:
    void render(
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
        float dt);

    static ImVec2 squareCenter(const RectI& board, bool flipped, Square sq);
    static void squareBounds(const RectI& board, bool flipped, Square sq, ImVec2& outMin, ImVec2& outMax);

private:
    void drawArrow(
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
        float alphaScale);

    void drawEvalBar(
        ImDrawList* dl,
        const RectI& board,
        bool boardFlipped,
        const EngineSnapshot& snap,
        const VisualConfig& vis,
        float dt,
        float alphaScale);

    void drawPvHud(
        ImDrawList* dl,
        const RectI& board,
        const EngineSnapshot& primary,
        const EngineSnapshot& secondary,
        bool comparisonMode,
        const VisualConfig& vis,
        float alphaScale);

    std::string lastPosKey_;
    float fadeTimer_ = 1.0f;
    int lastCommittedDepth_ = 0;

    std::vector<PvLine> committedLines_;
    std::string committedBestMove_;
    std::string committedPonderMove_;
    std::string committedThreatMove_;
    std::vector<PvLine> committedSecLines_;

    float animEvalFrac_ = 0.5f;
    float shimmerTime_ = 0.0f;

    struct AnimatedArrowState {
        bool initialized = false;
        ImVec2 curFrom{0, 0};
        ImVec2 curTo{0, 0};
        float curAlpha = 0.0f;
    };
    std::array<AnimatedArrowState, 8> animSlots_{};
};

} // namespace lca
