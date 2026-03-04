#pragma once
#include "tile.h"
#include <array>
#include <vector>
#include <random>
#include <stdexcept>

// 牌山（Wall）的表示与操作：洗牌、摸牌、岭上牌与宝牌指示牌管理。
namespace mahjong {

class Wall {
public:
    Wall();
    // 洗牌。
    void shuffle(std::mt19937& rng);
    // 调试用：直接指定完整的牌山（136 个 tile_id）。
    // tiles 必须是 [0, kNumTiles) 的一个排列，不能有缺失或重复。
    void set_tiles(const std::vector<int>& tiles);
    // 从可摸牌区域摸一张牌，若牌山已空返回 -1。
    int draw();
    // 从岭上牌区域摸一张牌（杠牌时使用），若无岭上牌可摸则返回 -1。
    int draw_rinshan();  
    // 剩余可摸牌数量。
    int remaining() const { return draw_pos_end_ - draw_pos_; }
    // 是否为空牌山。
    bool is_empty() const { return remaining() <= 0; }
    // 当前已经翻开的表宝牌枚数。
    int dora_count() const { return dora_revealed_; }
    // 获取第 idx 枚表宝牌的 tile_id。
    int dora_indicator(int idx) const;
    // 获取第 idx 枚里宝牌的 tile_id。
    int uradora_indicator(int idx) const;
    // 翻开新的表宝牌。
    void reveal_new_dora();
    // 获取整副牌山的 tile_id 数组。
    const std::array<int, kNumTiles>& all_tiles() const { return tiles_; }

private:
    // 整副牌山（含可摸牌 + 王牌），存放 tile_id。
    std::array<int, kNumTiles> tiles_;
    // 下一个可摸牌的位置（指向 0..121 区间）。
    int draw_pos_ = 0;
    // 可摸牌区域的上界（初始为 122，王牌占据其后的 14 张）。
    int draw_pos_end_ = 0;
    // 岭上牌当前位置（从王牌末尾向前移动）。
    int rinshan_pos_ = 0;
    // 当前已经翻开的表宝牌枚数（最多 5 枚）。
    int dora_revealed_ = 1;
};

} // namespace mahjong
