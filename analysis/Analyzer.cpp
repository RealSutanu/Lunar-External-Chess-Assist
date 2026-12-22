#include "analysis/Analyzer.hpp"
#include <cmath>
#include <algorithm>

namespace lca {

static bool isSlider(PieceType t) {
    return t == PieceType::Bishop || t == PieceType::Rook || t == PieceType::Queen;
}

static bool sliderMatchesDir(PieceType t, int df, int dr) {
    bool ortho = (df == 0 || dr == 0);
    if (t == PieceType::Queen) return true;
    if (t == PieceType::Rook) return ortho;
    if (t == PieceType::Bishop) return !ortho;
    return false;
}

PositionalReport Analyzer::analyzePosition(const BoardState& board, const AnalysisConfig& cfg) {
    PositionalReport rep;

    int nonPawnMaterial = 0;
    int whiteMat = 0, blackMat = 0;

    for (int r = 0; r < 8; ++r) {
        for (int f = 0; f < 8; ++f) {
            Square sq{f, r};
            if (board.isSquareAttacked(sq, Side::White)) rep.attackedByWhite.push_back(sq);
            if (board.isSquareAttacked(sq, Side::Black)) rep.attackedByBlack.push_back(sq);

            Piece p = board.at(sq);
            if (p.empty()) continue;
            if (p.type != PieceType::King) {
                int v = BoardState::pieceValueCp(p.type);
                if (p.side == Side::White) whiteMat += v;
                else blackMat += v;
                if (p.type != PieceType::Pawn) nonPawnMaterial += v;
            }
        }
    }

    rep.materialDiffCp = whiteMat - blackMat;
    if (nonPawnMaterial >= 4400 && board.fullmoveNumber <= 12) {
        rep.gamePhase = "Opening";
    } else if (nonPawnMaterial <= 2200) {
        rep.gamePhase = "Endgame";
    } else {
        rep.gamePhase = "Middlegame";
    }

    // King safety (pawn shield + enemy attackers near king)
    auto calcKingSafety = [&](Side s) -> int {
        Square k = board.findKing(s);
        if (!k.valid()) return 0;
        Side enemy = (s == Side::White) ? Side::Black : Side::White;
        int score = 80;
        int dir = (s == Side::White) ? 1 : -1;
        for (int df = -1; df <= 1; ++df) {
            int nf = k.file + df, nr = k.rank + dir;
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                Piece sp = board.at(nf, nr);
                if (sp.type == PieceType::Pawn && sp.side == s) score += 7;
                else score -= 6;
            }
        }
        int nearAttackers = 0;
        for (int df = -1; df <= 1; ++df) {
            for (int dr = -1; dr <= 1; ++dr) {
                int nf = k.file + df, nr = k.rank + dr;
                if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                    if (board.isSquareAttacked({nf, nr}, enemy)) ++nearAttackers;
                }
            }
        }
        score -= nearAttackers * 8;
        return std::clamp(score, 0, 100);
    };
    rep.whiteKingSafety = calcKingSafety(Side::White);
    rep.blackKingSafety = calcKingSafety(Side::Black);

    // 1. Hanging pieces
    if (cfg.tacticsHanging) {
        for (int r = 0; r < 8; ++r) {
            for (int f = 0; f < 8; ++f) {
                Square sq{f, r};
                Piece p = board.at(sq);
                if (p.empty() || p.type == PieceType::King) continue;
                Side enemy = (p.side == Side::White) ? Side::Black : Side::White;
                auto attackers = board.attackersOf(sq, enemy);
                if (attackers.empty()) continue;
                auto defenders = board.attackersOf(sq, p.side);
                int minAtkVal = 99999;
                for (const auto& a : attackers) {
                    minAtkVal = std::min(minAtkVal, BoardState::pieceValueCp(board.at(a).type));
                }
                int myVal = BoardState::pieceValueCp(p.type);
                if (defenders.empty() || minAtkVal < myVal) {
                    TacticalMotif tm;
                    tm.type = TacticalMotif::Type::Hanging;
                    tm.primarySq = sq;
                    tm.targetSqs = attackers;
                    tm.description = std::string(1, p.toFenChar()) + " on " + sq.toString() + " is hanging";
                    rep.tactics.push_back(std::move(tm));
                }
            }
        }
    }

    // 2. Forks
    if (cfg.tacticsForks) {
        for (int r = 0; r < 8; ++r) {
            for (int f = 0; f < 8; ++f) {
                Square sq{f, r};
                Piece p = board.at(sq);
                if (p.empty() || p.type == PieceType::King) continue;
                int myVal = BoardState::pieceValueCp(p.type);
                Side enemy = (p.side == Side::White) ? Side::Black : Side::White;

                std::vector<Square> forked;
                for (int tr = 0; tr < 8; ++tr) {
                    for (int tf = 0; tf < 8; ++tf) {
                        Square tsq{tf, tr};
                        Piece tp = board.at(tsq);
                        if (tp.empty() || tp.side != enemy) continue;
                        auto atks = board.attackersOf(tsq, p.side);
                        if (std::find(atks.begin(), atks.end(), sq) != atks.end()) {
                            bool undefended = board.attackersOf(tsq, enemy).empty();
                            if (BoardState::pieceValueCp(tp.type) > myVal || undefended || tp.type == PieceType::King) {
                                forked.push_back(tsq);
                            }
                        }
                    }
                }
                if (forked.size() >= 2) {
                    TacticalMotif tm;
                    tm.type = TacticalMotif::Type::Fork;
                    tm.primarySq = sq;
                    tm.targetSqs = std::move(forked);
                    tm.description = std::string(1, p.toFenChar()) + " on " + sq.toString() + " forks " + std::to_string(tm.targetSqs.size()) + " targets";
                    rep.tactics.push_back(std::move(tm));
                }
            }
        }
    }

    // 3. Pins & Skewers along rays
    if (cfg.tacticsPins || cfg.tacticsSkewers) {
        static constexpr int kDirs[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
        for (int r = 0; r < 8; ++r) {
            for (int f = 0; f < 8; ++f) {
                Square sq{f, r};
                Piece slider = board.at(sq);
                if (slider.empty() || !isSlider(slider.type)) continue;
                Side enemy = (slider.side == Side::White) ? Side::Black : Side::White;

                for (auto& d : kDirs) {
                    if (!sliderMatchesDir(slider.type, d[0], d[1])) continue;
                    Square firstSq{-1, -1}, secondSq{-1, -1};
                    int nf = f + d[0], nr = r + d[1];
                    while (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                        Piece cur = board.at(nf, nr);
                        if (!cur.empty()) {
                            if (!firstSq.valid()) firstSq = {nf, nr};
                            else { secondSq = {nf, nr}; break; }
                        }
                        nf += d[0];
                        nr += d[1];
                    }
                    if (firstSq.valid() && secondSq.valid()) {
                        Piece p1 = board.at(firstSq);
                        Piece p2 = board.at(secondSq);
                        if (p1.side == enemy && p2.side == enemy) {
                            int v1 = BoardState::pieceValueCp(p1.type);
                            int v2 = BoardState::pieceValueCp(p2.type);
                            if (cfg.tacticsPins && v2 > v1) {
                                TacticalMotif tm;
                                tm.type = TacticalMotif::Type::Pin;
                                tm.primarySq = firstSq;
                                tm.targetSqs = {sq, secondSq};
                                tm.description = firstSq.toString() + " pinned to " + secondSq.toString();
                                rep.tactics.push_back(std::move(tm));
                            } else if (cfg.tacticsSkewers && v1 > v2 && v1 >= 500) {
                                TacticalMotif tm;
                                tm.type = TacticalMotif::Type::Skewer;
                                tm.primarySq = firstSq;
                                tm.targetSqs = {sq, secondSq};
                                tm.description = firstSq.toString() + " skewered to " + secondSq.toString();
                                rep.tactics.push_back(std::move(tm));
                            }
                        }
                    }
                }
            }
        }
    }

    // 4. Discovered attacks
    if (cfg.tacticsDiscovered) {
        static constexpr int kDirs[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
        for (int r = 0; r < 8; ++r) {
            for (int f = 0; f < 8; ++f) {
                Square sq{f, r};
                Piece slider = board.at(sq);
                if (slider.empty() || !isSlider(slider.type)) continue;
                Side enemy = (slider.side == Side::White) ? Side::Black : Side::White;

                for (auto& d : kDirs) {
                    if (!sliderMatchesDir(slider.type, d[0], d[1])) continue;
                    Square blocker{-1, -1}, target{-1, -1};
                    int nf = f + d[0], nr = r + d[1];
                    while (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                        Piece cur = board.at(nf, nr);
                        if (!cur.empty()) {
                            if (!blocker.valid()) {
                                if (cur.side != slider.side) break;
                                blocker = {nf, nr};
                            } else {
                                if (cur.side == enemy) target = {nf, nr};
                                break;
                            }
                        }
                        nf += d[0];
                        nr += d[1];
                    }
                    if (blocker.valid() && target.valid()) {
                        Piece tp = board.at(target);
                        if (tp.type == PieceType::King || tp.type == PieceType::Queen ||
                            board.attackersOf(target, enemy).empty()) {
                            TacticalMotif tm;
                            tm.type = TacticalMotif::Type::Discovered;
                            tm.primarySq = blocker;
                            tm.targetSqs = {target};
                            tm.description = "Moving " + blocker.toString() + " discovers attack on " + target.toString();
                            rep.tactics.push_back(std::move(tm));
                        }
                    }
                }
            }
        }
    }

    // 5. Pawn structure
    if (cfg.pawnStructureEnabled) {
        std::array<int, 8> wFileCounts{}, bFileCounts{};
        for (int r = 0; r < 8; ++r) {
            for (int f = 0; f < 8; ++f) {
                Piece p = board.at(f, r);
                if (p.type == PieceType::Pawn) {
                    if (p.side == Side::White) wFileCounts[f]++;
                    else bFileCounts[f]++;
                }
            }
        }

        for (int r = 0; r < 8; ++r) {
            for (int f = 0; f < 8; ++f) {
                Piece p = board.at(f, r);
                if (p.type != PieceType::Pawn) continue;
                Square sq{f, r};
                bool isW = (p.side == Side::White);
                const auto& myCounts = isW ? wFileCounts : bFileCounts;

                // Doubled
                if (myCounts[f] > 1) {
                    if (isW) rep.pawns.doubledWhite.push_back(sq);
                    else rep.pawns.doubledBlack.push_back(sq);
                }

                // Isolated
                bool hasAdj = (f > 0 && myCounts[f - 1] > 0) || (f < 7 && myCounts[f + 1] > 0);
                if (!hasAdj) {
                    if (isW) rep.pawns.isolatedWhite.push_back(sq);
                    else rep.pawns.isolatedBlack.push_back(sq);
                }

                // Passed
                bool blockedByEnemyPawn = false;
                int dir = isW ? 1 : -1;
                for (int rr = r + dir; rr >= 0 && rr < 8; rr += dir) {
                    for (int df = -1; df <= 1; ++df) {
                        int nf = f + df;
                        if (nf >= 0 && nf < 8) {
                            Piece ep = board.at(nf, rr);
                            if (ep.type == PieceType::Pawn && ep.side != p.side) {
                                blockedByEnemyPawn = true;
                            }
                        }
                    }
                }
                if (!blockedByEnemyPawn) {
                    if (isW) rep.pawns.passedWhite.push_back(sq);
                    else rep.pawns.passedBlack.push_back(sq);
                }

                // Backward: no friendly pawn behind or beside on adjacent files, and stop square attacked by enemy pawn
                bool hasBehindAdj = false;
                for (int rr = r; rr >= 0 && rr < 8; rr -= dir) {
                    for (int df : {-1, 1}) {
                        int nf = f + df;
                        if (nf >= 0 && nf < 8) {
                            Piece fp = board.at(nf, rr);
                            if (fp.type == PieceType::Pawn && fp.side == p.side) hasBehindAdj = true;
                        }
                    }
                }
                if (!hasBehindAdj && hasAdj) {
                    int stopR = r + dir;
                    if (stopR >= 0 && stopR < 8) {
                        int atkR = stopR + dir;
                        bool stopAtk = false;
                        if (atkR >= 0 && atkR < 8) {
                            for (int df : {-1, 1}) {
                                int nf = f + df;
                                if (nf >= 0 && nf < 8) {
                                    Piece ep = board.at(nf, atkR);
                                    if (ep.type == PieceType::Pawn && ep.side != p.side) stopAtk = true;
                                }
                            }
                        }
                        if (stopAtk) {
                            if (isW) rep.pawns.backwardWhite.push_back(sq);
                            else rep.pawns.backwardBlack.push_back(sq);
                        }
                    }
                }
            }
        }
    }

    return rep;
}

std::string Analyzer::classifyMoveLoss(int cpLoss) {
    if (cpLoss <= 15) return "Best";
    if (cpLoss <= 45) return "Good";
    if (cpLoss <= 100) return "Inaccuracy";
    if (cpLoss <= 220) return "Mistake";
    return "Blunder";
}

float Analyzer::computeAccuracy(const std::vector<PgnMoveEntry>& moves, Side side) {
    double sum = 0.0;
    int cnt = 0;
    for (const auto& m : moves) {
        bool isWhiteMove = (m.ply % 2) == 1;
        if ((side == Side::White && !isWhiteMove) || (side == Side::Black && isWhiteMove)) continue;
        int loss = std::max(0, m.evalBeforeCp - m.evalAfterCp);
        double acc = 103.1668 * std::exp(-0.04354 * (loss / 10.0)) - 3.1669;
        sum += std::clamp(acc, 0.0, 100.0);
        ++cnt;
    }
    return cnt > 0 ? static_cast<float>(sum / cnt) : 100.0f;
}

} // namespace lca
