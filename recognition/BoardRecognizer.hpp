#pragma once

#include "capture/CaptureBackend.hpp"
#include "core/Chess.hpp"
#include <array>
#include <string>
#include <vector>
#include <mutex>

namespace lca {

struct PieceTemplateSet {
    static constexpr int kTplSize = 32;
    std::string name = "Default";
    bool calibrated = false;
    std::array<std::vector<float>, 12> templates;
    std::array<std::vector<float>, 12> masks;
    std::array<bool, 12> hasTemplate{};
    float lightSquareMean = 0.85f;
    float darkSquareMean = 0.45f;
};

struct RecognitionResult {
    BoardState board;
    std::string fen;
    bool flipped = false;
    std::array<float, 64> confidence{};
    RectI detectedGrid{0, 0, 0, 0};
    bool hasBothKings = false;
    int pieceCount = 0;
    int whiteCount = 0;
    int blackCount = 0;
    std::string statusNote;
    bool valid = false;
};

class BoardRecognizer {
public:
    BoardRecognizer();

    bool calibrateFromStartingPosition(const CapturedFrame& frame, bool blackAtBottom, const std::string& setName);
    bool saveActivePieceSet(const std::string& dir) const;

    bool savePieceSet(const std::string& dir, const PieceTemplateSet& set) const;
    bool loadPieceSet(const std::string& dir, const std::string& name);
    std::vector<std::string> listPieceSets(const std::string& dir) const;

    RecognitionResult recognize(
        const CapturedFrame& frame,
        bool autoOrientation,
        bool manualFlipped,
        bool autoSideToMove,
        Side manualSideToMove,
        const BoardState* previousBoard = nullptr);

    // Fast downsampled projection + checkerboard auto-detector for any theme/size
    static bool autoDetectBoardRegion(const CapturedFrame& screenFrame, const RectI& screenOrigin, RectI& outBoard);

    bool isCalibrated() const;
    std::string activeSetName() const;

private:
    struct SquareSample {
        std::array<float, 32 * 32> r{};
        std::array<float, 32 * 32> g{};
        std::array<float, 32 * 32> b{};
        std::array<float, 32 * 32> luma{};
        std::array<float, 32 * 32> fgMask{};
        float borderR = 0, borderG = 0, borderB = 0;
        float borderLuma = 0.5f;
        float fgFraction = 0.0f;
        float interiorLuma = 0.5f;
        float interiorStd = 0.0f;
    };

    static SquareSample extractSquareSample(const CapturedFrame& frame, float x0, float y0, float w, float h);
    static void computeForegroundMask(SquareSample& s);
    static float cosineSim(const std::vector<float>& a, const std::array<float, 32 * 32>& b);
    static float maskedCorr(const std::vector<float>& tpl, const std::vector<float>& tplMask,
                            const std::array<float, 32 * 32>& img, const std::array<float, 32 * 32>& imgMask);

    Piece classifySquareHeuristic(const SquareSample& s, float& outConf) const;
    Piece classifySquareTemplate(const SquareSample& s, float& outConf) const;

    mutable std::mutex mutex_;
    PieceTemplateSet activeSet_;
    Side inferredSide_ = Side::White;
    std::string lastBoardKey_;
};

} // namespace lca
