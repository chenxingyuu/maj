#pragma once
#include "tile.h"
#include <array>
#include <vector>

namespace mahjong {

struct WinGroup {
    enum Type : uint8_t { Shuntsu, Koutsu, Jantai };
    Type type;
    int tile_type;
};

struct WinDecomposition {
    std::vector<WinGroup> groups;
};

class Hand {
public:
    Hand();

    void add(int tile_type_id);
    void remove(int tile_type_id);
    void clear();

    int count(int tile_type_id) const { return tiles_[tile_type_id]; }
    int total() const;

    const std::array<int, kNumTileTypes>& tiles() const { return tiles_; }

    int shanten() const;
    int shanten_regular() const;
    int shanten_chiitoitsu() const;
    int shanten_kokushi() const;

    // Shanten assuming some open melds are already fixed on the table.
    // open_melds: number of complete melds (chi/pon/kan) outside this Hand.
    int shanten_with_open_melds(int open_melds) const;

    bool is_tenpai() const { return shanten() == 0; }
    bool is_agari() const { return shanten() == -1; }

    std::vector<int> waiting_tiles() const;
    std::vector<int> waiting_tiles_with_open_melds(int open_melds) const;

    std::vector<WinDecomposition> decompose() const;

private:
    std::array<int, kNumTileTypes> tiles_{};

    void scan_regular(int pos, int mentsu, int partial, bool has_jantai, int& best) const;
    void find_decompositions(int pos, std::vector<WinGroup>& current,
                             bool has_jantai, std::vector<WinDecomposition>& results) const;

    mutable std::array<int, kNumTileTypes> work_{};
};

} // namespace mahjong
