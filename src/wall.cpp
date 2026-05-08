#include "wall.h"
#include <algorithm>
#include <numeric>

// 牌山布局与摸牌、岭上牌、宝牌指示牌等逻辑的实现。
namespace mahjong {

// 初始化牌山。
Wall::Wall() {
    std::iota(tiles_.begin(), tiles_.end(), 0);
}
// 设置牌山。要求 `tiles` 是 0..kNumTiles-1 的一个真排列：
//   - 长度恰为 kNumTiles
//   - 每个元素都在 [0, kNumTiles) 内
//   - 没有重复元素
// 任何不满足上述条件的输入都会抛出 std::invalid_argument，避免下游"每种牌至多 4 张"
// 的不变量被静默破坏（BUGS.md C-5）。
void Wall::set_tiles(const std::vector<int>& tiles) {
    if (tiles.size() != kNumTiles) {
        throw std::invalid_argument("Wall::set_tiles expects 136 tiles");
    }
    std::array<int, kNumTiles> sorted{};
    std::copy(tiles.begin(), tiles.end(), sorted.begin());
    std::sort(sorted.begin(), sorted.end());
    for (int i = 0; i < static_cast<int>(kNumTiles); ++i) {
        if (sorted[i] != i) {
            throw std::invalid_argument(
                "Wall::set_tiles expects a permutation of 0..135 "
                "(no duplicates, no out-of-range tile ids)");
        }
    }
    std::copy(tiles.begin(), tiles.end(), tiles_.begin());
    // Dead wall:     last 14 tiles (indices 122..135)
    // Playable wall: first 122 tiles (indices 0..121)
    // Rinshan tiles: indices 135..132（杠牌时由高往低取）
    draw_pos_ = 0;
    draw_pos_end_ = 122;
    rinshan_pos_ = 135;
    dora_revealed_ = 1;
}

// 洗牌。
// 参数：随机数生成器。
void Wall::shuffle(std::mt19937& rng) {
    std::shuffle(tiles_.begin(), tiles_.end(), rng); // 洗牌。
    // Dead wall: last 14 tiles (indices 122-135)
    draw_pos_ = 0; // 可摸牌区域的起始位置。
    draw_pos_end_ = 122; // 可摸牌区域的上界。
    rinshan_pos_ = 135; // 岭上牌的起始位置。
    dora_revealed_ = 1; // 表宝牌的枚数。
}

// 从可摸牌区域摸一张牌，若牌山已空返回 -1。
// 返回值：摸到的牌的 tile_id。
int Wall::draw() {
    if (draw_pos_ >= draw_pos_end_) return -1; // 如果可摸牌区域已空，则返回 -1。
    int tid = tiles_[draw_pos_];
    draw_pos_ += 1; // 可摸牌区域的起始位置加 1。
    return tid;
}

// 从岭上牌区域摸一张牌（杠牌时使用），若无岭上牌可摸则返回 -1。
// 返回值：摸到的牌的 tile_id。
int Wall::draw_rinshan() {
    if (rinshan_pos_ < 132) return -1; // 如果岭上牌区域已空，则返回 -1。
    int tid = tiles_[rinshan_pos_];
    rinshan_pos_ -= 1; // 岭上牌的起始位置减 1。
    draw_pos_end_ -= 1; // 可摸牌区域的上界减 1。
    return tid;
}

// 获取第 idx 枚表宝牌的 tile_id。
// 参数：idx，表宝牌的索引。
// 返回值：表宝牌的 tile_id。
int Wall::dora_indicator(int idx) const {
    if (idx < 0 || idx >= dora_revealed_) return -1; // 如果表宝牌的索引小于 0 或大于等于表宝牌的枚数，则返回 -1。
    return tiles_[130 - idx * 2];
}

// 获取第 idx 枚里宝牌的 tile_id。
// 参数：idx，里宝牌的索引。
// 返回值：里宝牌的 tile_id。
int Wall::uradora_indicator(int idx) const {
    if (idx < 0 || idx >= dora_revealed_) return -1; // 如果里宝牌的索引小于 0 或大于等于表宝牌的枚数，则返回 -1。
    return tiles_[131 - idx * 2];
}

// 翻开新的表宝牌。
void Wall::reveal_new_dora() {
    if (dora_revealed_ < 5) { // 如果表宝牌的枚数小于 5，则表宝牌的枚数加 1。
        dora_revealed_ += 1; // 表宝牌的枚数加 1。
    }
}

} // namespace mahjong
