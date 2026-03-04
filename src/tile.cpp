#include "tile.h"

// 牌到字符串的转换实现。
// 主要用于日志、调试与 Python 侧展示。
namespace mahjong {

// 将牌种类 ID（0..33）转为简写字符串（如 "1m", "Ew" 等）。
// 参数：t，牌种类 ID。
// 返回值：牌种类的字符串表示。
std::string tile_type_to_string(int t) {
    static const char* names[] = { // 牌种类的字符串表示。
        "1m","2m","3m","4m","5m","6m","7m","8m","9m",
        "1p","2p","3p","4p","5p","6p","7p","8p","9p",
        "1s","2s","3s","4s","5s","6s","7s","8s","9s",
        "Ew","Sw","Ww","Nw","Hk","Ht","Ch"
    };
    if (t < 0 || t >= kNumTileTypes) return "??"; // 如果牌种类 ID 小于 0 或大于等于 kNumTileTypes，则返回 "??"。
    return names[t];
}

// 将具体牌 ID（0..135）转为字符串，红宝牌会带后缀 'r'。
// 参数：tile_id，具体的牌 ID。
// 返回值：牌的字符串表示。
std::string tile_to_string(int tile_id) {
    if (tile_id < 0 || tile_id >= kNumTiles) return "??"; // 如果牌的 ID 小于 0 或大于等于 kNumTiles，则返回 "??"。
    std::string s = tile_type_to_string(tile_type(tile_id));
    if (is_red_dora(tile_id)) s += "r"; // 如果牌是红宝牌，则添加 "r"。
    return s;
}

} // namespace mahjong
