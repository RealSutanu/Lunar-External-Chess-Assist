#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>

namespace lca {

struct Vec2f {
    float x = 0.0f;
    float y = 0.0f;
};

struct RectI {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    bool valid() const { return w > 16 && h > 16; }
    bool contains(int px, int py) const {
        return px >= x && px < (x + w) && py >= y && py < (y + h);
    }
};

struct Color4 {
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;

    uint32_t toImU32(float alphaScale = 1.0f) const {
        auto clampByte = [](float v) -> uint32_t {
            int iv = static_cast<int>(v * 255.0f + 0.5f);
            if (iv < 0) iv = 0;
            if (iv > 255) iv = 255;
            return static_cast<uint32_t>(iv);
        };
        uint32_t R = clampByte(r);
        uint32_t G = clampByte(g);
        uint32_t B = clampByte(b);
        uint32_t A = clampByte(a * alphaScale);
        return (A << 24) | (B << 16) | (G << 8) | R;
    }

    static Color4 fromHex(uint32_t rgb, float alpha = 1.0f) {
        return {
            ((rgb >> 16) & 0xFF) / 255.0f,
            ((rgb >> 8) & 0xFF) / 255.0f,
            (rgb & 0xFF) / 255.0f,
            alpha
        };
    }
};

enum class PieceType : uint8_t {
    None = 0,
    Pawn,
    Knight,
    Bishop,
    Rook,
    Queen,
    King
};

enum class Side : uint8_t {
    White = 0,
    Black = 1,
    None = 2
};

struct Piece {
    PieceType type = PieceType::None;
    Side side = Side::None;

    bool empty() const { return type == PieceType::None || side == Side::None; }

    char toFenChar() const {
        if (empty()) return '.';
        char c = ' ';
        switch (type) {
            case PieceType::Pawn:   c = 'p'; break;
            case PieceType::Knight: c = 'n'; break;
            case PieceType::Bishop: c = 'b'; break;
            case PieceType::Rook:   c = 'r'; break;
            case PieceType::Queen:  c = 'q'; break;
            case PieceType::King:   c = 'k'; break;
            default: return '.';
        }
        return (side == Side::White) ? static_cast<char>(c - 'a' + 'A') : c;
    }

    static Piece fromFenChar(char c) {
        Side s = (c >= 'A' && c <= 'Z') ? Side::White : Side::Black;
        char lc = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
        PieceType t = PieceType::None;
        switch (lc) {
            case 'p': t = PieceType::Pawn; break;
            case 'n': t = PieceType::Knight; break;
            case 'b': t = PieceType::Bishop; break;
            case 'r': t = PieceType::Rook; break;
            case 'q': t = PieceType::Queen; break;
            case 'k': t = PieceType::King; break;
            default: return {};
        }
        return {t, s};
    }

    int index12() const {
        if (empty()) return -1;
        return (side == Side::White ? 0 : 6) + (static_cast<int>(type) - 1);
    }
};

struct Square {
    int file = 0; // 0..7 (a..h)
    int rank = 0; // 0..7 (1..8)

    bool valid() const { return file >= 0 && file < 8 && rank >= 0 && rank < 8; }
    int index() const { return rank * 8 + file; }
    std::string toString() const {
        if (!valid()) return "--";
        return std::string{static_cast<char>('a' + file), static_cast<char>('1' + rank)};
    }
    static Square fromString(const std::string& s) {
        if (s.size() < 2) return {-1, -1};
        int f = s[0] - 'a';
        int r = s[1] - '1';
        Square sq{f, r};
        return sq.valid() ? sq : Square{-1, -1};
    }
    bool operator==(const Square& o) const { return file == o.file && rank == o.rank; }
    bool operator!=(const Square& o) const { return !(*this == o); }
};

struct ChessMove {
    Square from;
    Square to;
    PieceType promotion = PieceType::None;

    bool valid() const { return from.valid() && to.valid(); }
    std::string toUci() const {
        if (!valid()) return "";
        std::string s = from.toString() + to.toString();
        if (promotion != PieceType::None) {
            char p = 'q';
            switch (promotion) {
                case PieceType::Queen:  p = 'q'; break;
                case PieceType::Rook:   p = 'r'; break;
                case PieceType::Bishop: p = 'b'; break;
                case PieceType::Knight: p = 'n'; break;
                default: break;
            }
            s.push_back(p);
        }
        return s;
    }

    static ChessMove fromUci(const std::string& uci) {
        if (uci.size() < 4) return {};
        ChessMove m;
        m.from = Square::fromString(uci.substr(0, 2));
        m.to   = Square::fromString(uci.substr(2, 2));
        if (uci.size() >= 5) {
            switch (uci[4]) {
                case 'q': case 'Q': m.promotion = PieceType::Queen; break;
                case 'r': case 'R': m.promotion = PieceType::Rook; break;
                case 'b': case 'B': m.promotion = PieceType::Bishop; break;
                case 'n': case 'N': m.promotion = PieceType::Knight; break;
                default: break;
            }
        }
        return m;
    }
};

struct PvLine {
    int multipv = 1;
    int depth = 0;
    int seldepth = 0;
    int scoreCp = 0;
    bool isMate = false;
    int mateIn = 0;
    uint64_t nodes = 0;
    uint64_t nps = 0;
    int timeMs = 0;
    int hashfull = 0;
    std::vector<std::string> movesUci;
    std::vector<std::string> movesSan;
};

struct EngineSnapshot {
    std::string engineId;
    std::string engineName;
    std::string engineVersion;
    bool running = false;
    bool searching = false;
    std::string currentFen;
    int depth = 0;
    int seldepth = 0;
    uint64_t nps = 0;
    int timeMs = 0;
    int hashfull = 0;
    std::vector<PvLine> lines;
    std::string bestMoveUci;
    std::string ponderMoveUci;
    std::string threatMoveUci; // Opponent's best reply if they moved now
};

enum class CaptureBackendType : int {
    WGC = 0,
    DXGI = 1
};

enum class ThemeVariant : int {
    Dark = 0,
    OledBlack = 1,
    Light = 2,
    Christmas = 3
};

enum class FontStyle : int {
    Bahnschrift = 0,
    SegoeVar = 1
};

enum class AppTab : int {
    Board = 0,
    Engine = 1,
    Visual = 2,
    Analysis = 3,
    Config = 4,
    About = 5
};

} // namespace lca
