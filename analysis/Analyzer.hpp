#pragma once

#include "core/Chess.hpp"
#include "config/Config.hpp"
#include <vector>
#include <string>

namespace lca {

struct TacticalMotif {
    enum class Type { Hanging, Fork, Pin, Skewer, Discovered };
    Type type;
    Square primarySq;
    std::vector<Square> targetSqs;
    std::string description;
};

struct PawnStructureReport {
    std::vector<Square> isolatedWhite;
    std::vector<Square> isolatedBlack;
    std::vector<Square> doubledWhite;
    std::vector<Square> doubledBlack;
    std::vector<Square> backwardWhite;
    std::vector<Square> backwardBlack;
    std::vector<Square> passedWhite;
    std::vector<Square> passedBlack;
};

struct PositionalReport {
    std::vector<TacticalMotif> tactics;
    std::vector<Square> attackedByWhite;
    std::vector<Square> attackedByBlack;
    PawnStructureReport pawns;

    int materialDiffCp = 0; // + = White ahead
    int whiteKingSafety = 100; // 0..100
    int blackKingSafety = 100; // 0..100
    std::string gamePhase = "Opening"; // Opening / Middlegame / Endgame
};

struct EvalGraphPoint {
    int ply = 0;
    float evalPawns = 0.0f; // clamped -10..+10
    bool isMate = false;
    int mateIn = 0;
    std::string label;
};

class Analyzer {
public:
    static PositionalReport analyzePosition(const BoardState& board, const AnalysisConfig& cfg);
    static std::string classifyMoveLoss(int cpLoss);
    static float computeAccuracy(const std::vector<PgnMoveEntry>& moves, Side side);
};

} // namespace lca
