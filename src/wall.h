#pragma once
#include "tile.h"
#include <array>
#include <vector>
#include <random>
#include <stdexcept>

namespace mahjong {

class Wall {
public:
    Wall();

    void shuffle(std::mt19937& rng);

    // For debugging: directly set full wall tiles (136 tile_ids).
    // tiles must be a permutation of [0, kNumTiles).
    void set_tiles(const std::vector<int>& tiles);

    int draw();
    int draw_rinshan();
    int remaining() const { return draw_pos_end_ - draw_pos_; }
    bool is_empty() const { return remaining() <= 0; }

    int dora_count() const { return dora_revealed_; }
    int dora_indicator(int idx) const;
    int uradora_indicator(int idx) const;

    void reveal_new_dora();

    const std::array<int, kNumTiles>& all_tiles() const { return tiles_; }

private:
    std::array<int, kNumTiles> tiles_;
    int draw_pos_ = 0;
    int draw_pos_end_ = 0;
    int rinshan_pos_ = 0;
    int dora_revealed_ = 1;
};

} // namespace mahjong
