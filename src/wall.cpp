#include "wall.h"
#include <algorithm>
#include <numeric>

namespace mahjong {

Wall::Wall() {
    std::iota(tiles_.begin(), tiles_.end(), 0);
}

void Wall::set_tiles(const std::vector<int>& tiles) {
    if (tiles.size() != kNumTiles) {
        throw std::invalid_argument("Wall::set_tiles expects 136 tiles");
    }
    // Verify tiles form a permutation of [0, kNumTiles)
    std::array<int, kNumTiles> sorted{};
    std::copy(tiles.begin(), tiles.end(), sorted.begin());
    std::sort(sorted.begin(), sorted.end());
    for (int i = 0; i < kNumTiles; ++i) {
        if (sorted[i] != i) {
            throw std::invalid_argument("Wall::set_tiles expects tiles 0..135 without duplication");
        }
    }

    std::copy(tiles.begin(), tiles.end(), tiles_.begin());
    // Dead wall: last 14 tiles (indices 122-135)
    // Playable wall: first 122 tiles (indices 0-121)
    // Rinshan tiles: indices 135..132
    draw_pos_ = 0;
    draw_pos_end_ = 122;
    rinshan_pos_ = 135;
    dora_revealed_ = 1;
}

void Wall::shuffle(std::mt19937& rng) {
    std::shuffle(tiles_.begin(), tiles_.end(), rng);
    // Dead wall: last 14 tiles (indices 122-135)
    // Playable wall: first 122 tiles (indices 0-121)
    // Rinshan tiles: indices 134, 133, 132, 131 (4 tiles from end of dead wall)
    // Dora indicators: indices 130, 128, 126, 124, 122 (5 slots, odd positions)
    // Uradora indicators: indices 129, 127, 125, 123, 121... actually let me use standard layout
    //
    // Layout of dead wall (14 tiles, indices 122..135):
    //   Dora indicators:   tiles[130], tiles[128], tiles[126], tiles[124], tiles[122]
    //   Uradora indicators: tiles[131], tiles[129], tiles[127], tiles[125], tiles[123]
    //   Rinshan tiles:     tiles[135], tiles[134], tiles[133], tiles[132]
    draw_pos_ = 0;
    draw_pos_end_ = 122;  // 136 - 14 dead wall tiles
    rinshan_pos_ = 135;
    dora_revealed_ = 1;
}

int Wall::draw() {
    if (draw_pos_ >= draw_pos_end_) return -1;
    int tid = tiles_[draw_pos_];
    draw_pos_ += 1;
    return tid;
}

int Wall::draw_rinshan() {
    if (rinshan_pos_ < 132) return -1;
    int tid = tiles_[rinshan_pos_];
    rinshan_pos_ -= 1;
    draw_pos_end_ -= 1;
    return tid;
}

int Wall::dora_indicator(int idx) const {
    if (idx < 0 || idx >= dora_revealed_) return -1;
    return tiles_[130 - idx * 2];
}

int Wall::uradora_indicator(int idx) const {
    if (idx < 0 || idx >= dora_revealed_) return -1;
    return tiles_[131 - idx * 2];
}

void Wall::reveal_new_dora() {
    if (dora_revealed_ < 5) {
        dora_revealed_ += 1;
    }
}

} // namespace mahjong
