#pragma once
#include <cstdint>
#include <string>

// 牌相关的常量与工具函数。
// 整个引擎中所有牌使用「种类 + 副本索引」的编码方式：
// - 共有 34 种牌（万/筒/索各 9 种 + 7 种字牌），记为 tile_type 0..33；
// - 每种牌有 4 张，对应 tile_index 0..3；
// - 完整的牌 ID（tile_id）范围是 0..135，总数 34 * 4 = 136 张。
namespace mahjong {

// 牌种类总数：34 种（万/筒/索 27 张 + 字牌 7 张）。
constexpr int kNumTileTypes = 34;
// 整副牌的总张数：34 种 * 每种 4 张 = 136 张。
constexpr int kNumTiles = 136;
// 每种牌的张数（四张相同牌）。
constexpr int kTilesPerType = 4;

// 各花色/字牌在类型编号中的起始位置。
// 0-8: 万子，9-17: 筒子，18-26: 索子，27-30: 风牌，31-33: 三元牌。
constexpr int kManStart = 0;
constexpr int kPinStart = 9;
constexpr int kSouStart = 18;
constexpr int kWindStart = 27;
constexpr int kDragonStart = 31;

// 风牌与三元牌对应的类型编号。
constexpr int kEast = 27;  // 东
constexpr int kSouth = 28; // 南
constexpr int kWest = 29;  // 西
constexpr int kNorth = 30; // 北
constexpr int kHaku = 31;  // 發
constexpr int kHatsu = 32; // 白
constexpr int kChun = 33;  // 中

// 根据牌 ID（0..135）还原出牌种类 ID（0..33）。
inline int tile_type(int tile_id) { return tile_id / kTilesPerType; }
// 根据牌 ID 取得该牌在同种牌中的索引（0..3）。
inline int tile_index(int tile_id) { return tile_id % kTilesPerType; }
// 由牌种类 ID 与副本索引合成唯一的牌 ID。
inline int make_tile_id(int type, int index) { return type * kTilesPerType + index; }

// 各种牌型分类判断（传入的是牌种类 ID，而不是具体牌 ID）。
inline bool is_man(int t) { return t >= kManStart && t < kPinStart; }
inline bool is_pin(int t) { return t >= kPinStart && t < kSouStart; }
inline bool is_sou(int t) { return t >= kSouStart && t < kWindStart; }
inline bool is_suit(int t) { return t < kWindStart; }
inline bool is_wind(int t) { return t >= kWindStart && t < kDragonStart; }
inline bool is_dragon(int t) { return t >= kDragonStart && t < kNumTileTypes; }
inline bool is_honor(int t) { return t >= kWindStart; }

// 幺九牌中的「幺/九」：1 或 9 数牌。
inline bool is_terminal(int t) {
    if (!is_suit(t)) return false;
    int n = t % 9;
    return n == 0 || n == 8;
}

// 幺九牌（幺九 + 字牌），用于国士/混老头等役种。
inline bool is_yaochuuhai(int t) { return is_terminal(t) || is_honor(t); }

// 绿一色判定中使用的「绿牌」集合（23468 索 + 发）。
inline bool is_green_tile(int t) {
    return t == 19 || t == 20 || t == 21 || t == 23 || t == 25 || t == kHatsu;
}

// 将牌种类映射到花色编号：0=万, 1=筒, 2=索, -1=字牌。
inline int suit_of(int t) {
    if (t < kPinStart) return 0;
    if (t < kSouStart) return 1;
    if (t < kWindStart) return 2;
    return -1;
}

// 数牌的点数（0..8 对应 1..9），字牌返回 -1。
inline int number_of(int t) {
    if (!is_suit(t)) return -1;
    return t % 9;
}

// 赤宝牌（红 5）判定：万/筒/索的 5，对应 index==0 的那一张。
// 在一副牌中最多 3 张红宝牌：5m, 5p, 5s 各 1 张。
inline bool is_red_dora(int tile_id) {
    int t = tile_type(tile_id);
    return tile_index(tile_id) == 0 && (t == 4 || t == 13 || t == 22);
}

// 根据宝牌指示牌计算真正的宝牌种类：
// - 数牌：按花色内循环 1..9
// - 场风：东南西北循环
// - 三元牌：白发中循环
inline int dora_from_indicator(int indicator_type) {
    if (is_suit(indicator_type)) {
        int base = (indicator_type / 9) * 9;
        return base + (indicator_type % 9 + 1) % 9;
    }
    if (is_wind(indicator_type)) {
        return kWindStart + (indicator_type - kWindStart + 1) % 4;
    }
    return kDragonStart + (indicator_type - kDragonStart + 1) % 3;
}

// 将牌种类 ID（0..33）转为简写字符串（如 \"1m\", \"Ew\" 等）。
std::string tile_type_to_string(int t);
// 将具体牌 ID（0..135）转为字符串，红宝牌会带后缀 'r'。
std::string tile_to_string(int tile_id);

// 幺九牌的牌种类列表（1/9 万筒索 + 七种字牌），用于国士等模式。
constexpr int kYaochuuTypes[] = {0, 8, 9, 17, 18, 26, 27, 28, 29, 30, 31, 32, 33};
constexpr int kNumYaochuu = 13;

} // namespace mahjong
