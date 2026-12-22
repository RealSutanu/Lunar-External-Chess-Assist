#pragma once

#include "core/Types.hpp"
#include <array>
#include <string>
#include <vector>
#include <map>

namespace lca {

struct BoardState {
    std::array<Piece, 64> squares{};
    Side sideToMove = Side::White;
    bool castlingWK = true;
    bool castlingWQ = true;
    bool castlingBK = true;
    bool castlingBQ = true;
    Square epSquare{-1, -1};
    int halfmoveClock = 0;
    int fullmoveNumber = 1;

    static BoardState startingPosition();
    bool setFromFen(const std::string& fen);
    std::string toFen() const;
    std::string boardOnlyKey() const; // 64-char piece placement for change detection

    Piece at(int file, int rank) const {
        if (file < 0 || file >= 8 || rank < 0 || rank >= 8) return {};
        return squares[rank * 8 + file];
    }
    Piece at(Square sq) const { return at(sq.file, sq.rank); }
    void setAt(int file, int rank, Piece p) {
        if (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
            squares[rank * 8 + file] = p;
        }
    }
    void setAt(Square sq, Piece p) { setAt(sq.file, sq.rank, p); }

    Square findKing(Side s) const;
    bool isSquareAttacked(Square sq, Side bySide) const;
    std::vector<Square> attackersOf(Square sq, Side bySide) const;
    bool inCheck(Side s) const;

    std::vector<ChessMove> generatePseudoLegalMoves() const;
    std::vector<ChessMove> generateLegalMoves() const;
    bool makeMove(const ChessMove& m);

    std::string moveToSan(const ChessMove& m) const;
    ChessMove sanToMove(const std::string& san) const;

    static int pieceValueCp(PieceType t);
};

struct PgnMoveEntry {
    int ply = 0;
    std::string san;
    std::string uci;
    std::string fenBefore;
    std::string fenAfter;
    int evalBeforeCp = 0;
    int evalAfterCp = 0;
    std::string bestMoveUci;
    std::string bestMoveSan;
    std::string classification; // "Best", "Good", "Inaccuracy", "Mistake", "Blunder"
};

struct PgnGame {
    std::map<std::string, std::string> headers;
    std::vector<PgnMoveEntry> moves;
    std::string result = "*";
};

PgnGame parsePgn(const std::string& pgnText);

} // namespace lca
