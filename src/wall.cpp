#include "wall.h"
#include <algorithm>
#include <numeric>

// 牌山布局与摸牌、岭上牌、宝牌指示牌等逻辑的实现。
namespace mahjong {

// 初始化牌山。
Wall::Wall() {
    std::iota(tiles_.begin(), tiles_.end(), 0);
}
// 设置牌山。
// 参数：tiles，一个包含 136 个 tile_id 的排列。
void Wall::set_tiles(const std::vector<int>& tiles) {
    if (tiles.size() != kNumTiles) { // 如果 tiles 的数量不等于 kNumTiles，则抛出异常。
        throw std::invalid_argument("Wall::set_tiles expects 136 tiles"); // 抛出异常。
    }
    // 验证 tiles 是否为 [0, kNumTiles) 的一个排列，不能有缺失或重复。
    std::array<int, kNumTiles> sorted{}; // 排序后的 tiles。
    std::copy(tiles.begin(), tiles.end(), sorted.begin()); // 复制 tiles 到 sorted。
    std::sort(sorted.begin(), sorted.end()); // 排序。
    std::copy(tiles.begin(), tiles.end(), tiles_.begin());
    // Dead wall: last 14 tiles (indices 122-135) 王牌。
    // Playable wall: first 122 tiles (indices 0-121) 可摸牌区域。
    // Rinshan tiles: indices 135..132 岭上牌。
    draw_pos_ = 0; // 可摸牌区域的起始位置。
    draw_pos_end_ = 122; // 可摸牌区域的上界。
    rinshan_pos_ = 135; // 岭上牌的起始位置。
    dora_revealed_ = 1; // 表宝牌的枚数。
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
