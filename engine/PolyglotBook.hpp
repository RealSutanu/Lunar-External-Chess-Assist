#pragma once

#include "core/Chess.hpp"
#include <string>
#include <vector>
#include <cstdint>

namespace lca {

struct BookEntry {
    uint64_t key = 0;
    uint16_t rawMove = 0;
    uint16_t weight = 0;
    uint32_t learn = 0;
    ChessMove move;
};

class PolyglotBook {
public:
    bool load(const std::string& path);
    void unload();
    bool isLoaded() const { return !entries_.empty(); }
    const std::string& path() const { return path_; }

    std::vector<BookEntry> probe(const BoardState& board) const;
    ChessMove pickMove(const BoardState& board, int varietyMode, const std::string& linePref) const;

    static uint64_t computePolyglotKey(const BoardState& board);

private:
    std::string path_;
    std::vector<BookEntry> entries_;
};

} // namespace lca
