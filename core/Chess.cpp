#include "core/Chess.hpp"

#include <sstream>
#include <algorithm>
#include <cctype>
#include <cmath>

namespace lca {

int BoardState::pieceValueCp(PieceType t) {
    switch (t) {
        case PieceType::Pawn:   return 100;
        case PieceType::Knight: return 320;
        case PieceType::Bishop: return 330;
        case PieceType::Rook:   return 500;
        case PieceType::Queen:  return 900;
        case PieceType::King:   return 20000;
        default: return 0;
    }
}

BoardState BoardState::startingPosition() {
    BoardState b;
    b.setFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    return b;
}

bool BoardState::setFromFen(const std::string& fen) {
    std::istringstream iss(fen);
    std::string placement, stm, castling, ep;
    if (!(iss >> placement)) return false;

    std::array<Piece, 64> newSq{};
    int rank = 7;
    int file = 0;
    for (char c : placement) {
        if (c == '/') {
            if (file != 8 || rank <= 0) return false;
            --rank;
            file = 0;
        } else if (c >= '1' && c <= '8') {
            file += (c - '0');
            if (file > 8) return false;
        } else {
            Piece p = Piece::fromFenChar(c);
            if (p.empty() || file >= 8 || rank < 0) return false;
            newSq[rank * 8 + file] = p;
            ++file;
        }
    }
    if (rank != 0 || file != 8) return false;

    squares = newSq;

    if (iss >> stm) {
        sideToMove = (stm == "b" || stm == "B") ? Side::Black : Side::White;
    } else {
        sideToMove = Side::White;
    }

    castlingWK = castlingWQ = castlingBK = castlingBQ = false;
    if (iss >> castling) {
        if (castling != "-") {
            for (char c : castling) {
                if (c == 'K') castlingWK = true;
                else if (c == 'Q') castlingWQ = true;
                else if (c == 'k') castlingBK = true;
                else if (c == 'q') castlingBQ = true;
            }
        }
    }

    epSquare = {-1, -1};
    if (iss >> ep) {
        if (ep != "-") epSquare = Square::fromString(ep);
    }

    if (!(iss >> halfmoveClock)) halfmoveClock = 0;
    if (!(iss >> fullmoveNumber)) fullmoveNumber = 1;
    if (fullmoveNumber < 1) fullmoveNumber = 1;
    return true;
}

std::string BoardState::boardOnlyKey() const {
    std::string key;
    key.reserve(64);
    for (int r = 7; r >= 0; --r) {
        for (int f = 0; f < 8; ++f) {
            key.push_back(at(f, r).toFenChar());
        }
    }
    return key;
}

std::string BoardState::toFen() const {
    std::string out;
    for (int r = 7; r >= 0; --r) {
        int emptyCount = 0;
        for (int f = 0; f < 8; ++f) {
            Piece p = at(f, r);
            if (p.empty()) {
                ++emptyCount;
            } else {
                if (emptyCount > 0) {
                    out += std::to_string(emptyCount);
                    emptyCount = 0;
                }
                out.push_back(p.toFenChar());
            }
        }
        if (emptyCount > 0) out += std::to_string(emptyCount);
        if (r > 0) out.push_back('/');
    }
    out += (sideToMove == Side::White) ? " w " : " b ";
    std::string cas;
    if (castlingWK) cas.push_back('K');
    if (castlingWQ) cas.push_back('Q');
    if (castlingBK) cas.push_back('k');
    if (castlingBQ) cas.push_back('q');
    out += cas.empty() ? "-" : cas;
    out += " ";
    out += epSquare.valid() ? epSquare.toString() : "-";
    out += " " + std::to_string(halfmoveClock) + " " + std::to_string(fullmoveNumber);
    return out;
}

Square BoardState::findKing(Side s) const {
    for (int r = 0; r < 8; ++r) {
        for (int f = 0; f < 8; ++f) {
            Piece p = at(f, r);
            if (p.type == PieceType::King && p.side == s) {
                return {f, r};
            }
        }
    }
    return {-1, -1};
}

std::vector<Square> BoardState::attackersOf(Square sq, Side bySide) const {
    std::vector<Square> res;
    if (!sq.valid() || bySide == Side::None) return res;

    // Pawns
    int pawnDir = (bySide == Side::White) ? -1 : 1;
    for (int df : {-1, 1}) {
        int f = sq.file + df;
        int r = sq.rank + pawnDir;
        Piece p = at(f, r);
        if (p.side == bySide && p.type == PieceType::Pawn) res.push_back({f, r});
    }

    // Knights
    static constexpr int kKnightD[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
    for (auto& d : kKnightD) {
        int f = sq.file + d[0], r = sq.rank + d[1];
        Piece p = at(f, r);
        if (p.side == bySide && p.type == PieceType::Knight) res.push_back({f, r});
    }

    // King
    for (int df = -1; df <= 1; ++df) {
        for (int dr = -1; dr <= 1; ++dr) {
            if (df == 0 && dr == 0) continue;
            int f = sq.file + df, r = sq.rank + dr;
            Piece p = at(f, r);
            if (p.side == bySide && p.type == PieceType::King) res.push_back({f, r});
        }
    }

    // Orthogonal (Rook / Queen)
    static constexpr int kOrtho[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (auto& d : kOrtho) {
        int f = sq.file + d[0], r = sq.rank + d[1];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            Piece p = at(f, r);
            if (!p.empty()) {
                if (p.side == bySide && (p.type == PieceType::Rook || p.type == PieceType::Queen)) {
                    res.push_back({f, r});
                }
                break;
            }
            f += d[0];
            r += d[1];
        }
    }

    // Diagonal (Bishop / Queen)
    static constexpr int kDiag[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
    for (auto& d : kDiag) {
        int f = sq.file + d[0], r = sq.rank + d[1];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            Piece p = at(f, r);
            if (!p.empty()) {
                if (p.side == bySide && (p.type == PieceType::Bishop || p.type == PieceType::Queen)) {
                    res.push_back({f, r});
                }
                break;
            }
            f += d[0];
            r += d[1];
        }
    }

    return res;
}

bool BoardState::isSquareAttacked(Square sq, Side bySide) const {
    return !attackersOf(sq, bySide).empty();
}

bool BoardState::inCheck(Side s) const {
    Square k = findKing(s);
    if (!k.valid()) return false;
    return isSquareAttacked(k, s == Side::White ? Side::Black : Side::White);
}

std::vector<ChessMove> BoardState::generatePseudoLegalMoves() const {
    std::vector<ChessMove> moves;
    Side us = sideToMove;
    Side them = (us == Side::White) ? Side::Black : Side::White;

    for (int r = 0; r < 8; ++r) {
        for (int f = 0; f < 8; ++f) {
            Piece p = at(f, r);
            if (p.empty() || p.side != us) continue;
            Square from{f, r};

            switch (p.type) {
                case PieceType::Pawn: {
                    int dir = (us == Side::White) ? 1 : -1;
                    int startRank = (us == Side::White) ? 1 : 6;
                    int promoRank = (us == Side::White) ? 7 : 0;

                    auto addPawnMove = [&](Square to) {
                        if (to.rank == promoRank) {
                            for (PieceType pt : {PieceType::Queen, PieceType::Rook, PieceType::Bishop, PieceType::Knight}) {
                                moves.push_back({from, to, pt});
                            }
                        } else {
                            moves.push_back({from, to, PieceType::None});
                        }
                    };

                    if (at(f, r + dir).empty() && r + dir >= 0 && r + dir < 8) {
                        addPawnMove({f, r + dir});
                        if (r == startRank && at(f, r + 2 * dir).empty()) {
                            moves.push_back({from, {f, r + 2 * dir}, PieceType::None});
                        }
                    }

                    for (int df : {-1, 1}) {
                        int nf = f + df, nr = r + dir;
                        if (nf < 0 || nf >= 8 || nr < 0 || nr >= 8) continue;
                        Piece cap = at(nf, nr);
                        if (!cap.empty() && cap.side == them) {
                            addPawnMove({nf, nr});
                        } else if (epSquare.valid() && epSquare.file == nf && epSquare.rank == nr) {
                            moves.push_back({from, {nf, nr}, PieceType::None});
                        }
                    }
                    break;
                }
                case PieceType::Knight: {
                    static constexpr int kD[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
                    for (auto& d : kD) {
                        int nf = f + d[0], nr = r + d[1];
                        if (nf < 0 || nf >= 8 || nr < 0 || nr >= 8) continue;
                        Piece t = at(nf, nr);
                        if (t.empty() || t.side == them) moves.push_back({from, {nf, nr}, PieceType::None});
                    }
                    break;
                }
                case PieceType::Bishop:
                case PieceType::Rook:
                case PieceType::Queen: {
                    static constexpr int kDirs[8][2] = {
                        {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}
                    };
                    int startIdx = (p.type == PieceType::Bishop) ? 4 : 0;
                    int endIdx   = (p.type == PieceType::Rook)   ? 4 : 8;
                    for (int i = startIdx; i < endIdx; ++i) {
                        int nf = f + kDirs[i][0], nr = r + kDirs[i][1];
                        while (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                            Piece t = at(nf, nr);
                            if (t.empty()) {
                                moves.push_back({from, {nf, nr}, PieceType::None});
                            } else {
                                if (t.side == them) moves.push_back({from, {nf, nr}, PieceType::None});
                                break;
                            }
                            nf += kDirs[i][0];
                            nr += kDirs[i][1];
                        }
                    }
                    break;
                }
                case PieceType::King: {
                    for (int df = -1; df <= 1; ++df) {
                        for (int dr = -1; dr <= 1; ++dr) {
                            if (df == 0 && dr == 0) continue;
                            int nf = f + df, nr = r + dr;
                            if (nf < 0 || nf >= 8 || nr < 0 || nr >= 8) continue;
                            Piece t = at(nf, nr);
                            if (t.empty() || t.side == them) moves.push_back({from, {nf, nr}, PieceType::None});
                        }
                    }
                    // Castling
                    int homeRank = (us == Side::White) ? 0 : 7;
                    if (f == 4 && r == homeRank && !inCheck(us)) {
                        bool canK = (us == Side::White) ? castlingWK : castlingBK;
                        bool canQ = (us == Side::White) ? castlingWQ : castlingBQ;
                        if (canK && at(5, homeRank).empty() && at(6, homeRank).empty() &&
                            at(7, homeRank).type == PieceType::Rook && at(7, homeRank).side == us &&
                            !isSquareAttacked({5, homeRank}, them) && !isSquareAttacked({6, homeRank}, them)) {
                            moves.push_back({from, {6, homeRank}, PieceType::None});
                        }
                        if (canQ && at(3, homeRank).empty() && at(2, homeRank).empty() && at(1, homeRank).empty() &&
                            at(0, homeRank).type == PieceType::Rook && at(0, homeRank).side == us &&
                            !isSquareAttacked({3, homeRank}, them) && !isSquareAttacked({2, homeRank}, them)) {
                            moves.push_back({from, {2, homeRank}, PieceType::None});
                        }
                    }
                    break;
                }
                default: break;
            }
        }
    }
    return moves;
}

std::vector<ChessMove> BoardState::generateLegalMoves() const {
    auto pseudo = generatePseudoLegalMoves();
    std::vector<ChessMove> legal;
    legal.reserve(pseudo.size());
    Side us = sideToMove;
    for (const auto& m : pseudo) {
        BoardState copy = *this;
        if (copy.makeMove(m)) {
            if (!copy.inCheck(us)) {
                legal.push_back(m);
            }
        }
    }
    return legal;
}

bool BoardState::makeMove(const ChessMove& m) {
    if (!m.valid()) return false;
    Piece moving = at(m.from);
    if (moving.empty() || moving.side != sideToMove) return false;
    Piece target = at(m.to);

    bool isCapture = !target.empty();
    bool isEp = (moving.type == PieceType::Pawn && epSquare.valid() && m.to == epSquare && target.empty());
    if (isEp) {
        isCapture = true;
        setAt(m.to.file, m.from.rank, {});
    }

    // Castling rook move
    if (moving.type == PieceType::King && std::abs(m.to.file - m.from.file) == 2) {
        int r = m.from.rank;
        if (m.to.file == 6) {
            setAt(5, r, at(7, r));
            setAt(7, r, {});
        } else if (m.to.file == 2) {
            setAt(3, r, at(0, r));
            setAt(0, r, {});
        }
    }

    // Update castling rights
    if (moving.type == PieceType::King) {
        if (moving.side == Side::White) { castlingWK = castlingWQ = false; }
        else { castlingBK = castlingBQ = false; }
    }
    if (m.from.file == 0 && m.from.rank == 0) castlingWQ = false;
    if (m.from.file == 7 && m.from.rank == 0) castlingWK = false;
    if (m.from.file == 0 && m.from.rank == 7) castlingBQ = false;
    if (m.from.file == 7 && m.from.rank == 7) castlingBK = false;
    if (m.to.file == 0 && m.to.rank == 0) castlingWQ = false;
    if (m.to.file == 7 && m.to.rank == 0) castlingWK = false;
    if (m.to.file == 0 && m.to.rank == 7) castlingBQ = false;
    if (m.to.file == 7 && m.to.rank == 7) castlingBK = false;

    // En passant target
    epSquare = {-1, -1};
    if (moving.type == PieceType::Pawn && std::abs(m.to.rank - m.from.rank) == 2) {
        epSquare = {m.from.file, (m.from.rank + m.to.rank) / 2};
    }

    Piece placed = moving;
    if (moving.type == PieceType::Pawn && m.promotion != PieceType::None) {
        placed.type = m.promotion;
    }
    setAt(m.to, placed);
    setAt(m.from, {});

    if (moving.type == PieceType::Pawn || isCapture) halfmoveClock = 0;
    else ++halfmoveClock;

    if (sideToMove == Side::Black) ++fullmoveNumber;
    sideToMove = (sideToMove == Side::White) ? Side::Black : Side::White;
    return true;
}

std::string BoardState::moveToSan(const ChessMove& m) const {
    if (!m.valid()) return "";
    Piece p = at(m.from);
    if (p.empty()) return m.toUci();

    if (p.type == PieceType::King && std::abs(m.to.file - m.from.file) == 2) {
        std::string cas = (m.to.file == 6) ? "O-O" : "O-O-O";
        BoardState next = *this;
        next.makeMove(m);
        if (next.inCheck(next.sideToMove)) {
            cas += next.generateLegalMoves().empty() ? "#" : "+";
        }
        return cas;
    }

    std::string san;
    bool isCap = !at(m.to).empty() || (p.type == PieceType::Pawn && m.to == epSquare);

    if (p.type == PieceType::Pawn) {
        if (isCap) {
            san.push_back(static_cast<char>('a' + m.from.file));
            san.push_back('x');
        }
        san += m.to.toString();
        if (m.promotion != PieceType::None) {
            san.push_back('=');
            san.push_back(static_cast<char>(std::toupper(Piece{m.promotion, Side::White}.toFenChar())));
        }
    } else {
        san.push_back(static_cast<char>(std::toupper(p.toFenChar())));
        auto legal = generateLegalMoves();
        bool sameFile = false, sameRank = false, ambig = false;
        for (const auto& lm : legal) {
            if (lm.to == m.to && lm.from != m.from && at(lm.from).type == p.type) {
                ambig = true;
                if (lm.from.file == m.from.file) sameFile = true;
                if (lm.from.rank == m.from.rank) sameRank = true;
            }
        }
        if (ambig) {
            if (!sameFile) san.push_back(static_cast<char>('a' + m.from.file));
            else if (!sameRank) san.push_back(static_cast<char>('1' + m.from.rank));
            else {
                san.push_back(static_cast<char>('a' + m.from.file));
                san.push_back(static_cast<char>('1' + m.from.rank));
            }
        }
        if (isCap) san.push_back('x');
        san += m.to.toString();
    }

    BoardState next = *this;
    next.makeMove(m);
    if (next.inCheck(next.sideToMove)) {
        san += next.generateLegalMoves().empty() ? "#" : "+";
    }
    return san;
}

ChessMove BoardState::sanToMove(const std::string& rawSan) const {
    std::string s = rawSan;
    while (!s.empty() && (s.back() == '+' || s.back() == '#' || s.back() == '!' || s.back() == '?')) {
        s.pop_back();
    }
    if (s.empty()) return {};

    auto legal = generateLegalMoves();
    for (const auto& m : legal) {
        std::string cand = moveToSan(m);
        while (!cand.empty() && (cand.back() == '+' || cand.back() == '#')) cand.pop_back();
        if (cand == s) return m;
    }
    return {};
}

PgnGame parsePgn(const std::string& pgnText) {
    PgnGame game;
    BoardState board = BoardState::startingPosition();

    std::string body;
    std::istringstream lines(pgnText);
    std::string line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() >= 2 && line.front() == '[') {
            auto sp = line.find(' ');
            auto q1 = line.find('"');
            auto q2 = line.rfind('"');
            if (sp != std::string::npos && q1 != std::string::npos && q2 > q1) {
                std::string key = line.substr(1, sp - 1);
                std::string val = line.substr(q1 + 1, q2 - q1 - 1);
                game.headers[key] = val;
                if (key == "FEN") board.setFromFen(val);
            }
        } else {
            body += line + " ";
        }
    }

    // Strip comments {...} and variations (...)
    std::string clean;
    int braceDepth = 0, parenDepth = 0;
    for (size_t i = 0; i < body.size(); ++i) {
        char c = body[i];
        if (c == '{') { ++braceDepth; continue; }
        if (c == '}') { if (braceDepth > 0) --braceDepth; continue; }
        if (c == '(') { ++parenDepth; continue; }
        if (c == ')') { if (parenDepth > 0) --parenDepth; continue; }
        if (braceDepth == 0 && parenDepth == 0) clean.push_back(c);
    }

    std::istringstream tokStream(clean);
    std::string tok;
    int ply = 0;
    while (tokStream >> tok) {
        if (tok == "1-0" || tok == "0-1" || tok == "1/2-1/2" || tok == "*") {
            game.result = tok;
            break;
        }
        // Skip move numbers like "1.", "12...", "1.e4"
        auto dotPos = tok.rfind('.');
        if (dotPos != std::string::npos) {
            if (dotPos == tok.size() - 1) continue;
            tok = tok.substr(dotPos + 1);
        }
        if (tok.empty() || tok[0] == '$') continue;

        ChessMove m = board.sanToMove(tok);
        if (!m.valid()) break;

        PgnMoveEntry entry;
        entry.ply = ++ply;
        entry.san = board.moveToSan(m);
        entry.uci = m.toUci();
        entry.fenBefore = board.toFen();
        board.makeMove(m);
        entry.fenAfter = board.toFen();
        game.moves.push_back(std::move(entry));
    }
    return game;
}

} // namespace lca
