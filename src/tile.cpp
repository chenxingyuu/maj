#include "tile.h"

namespace mahjong {

std::string tile_type_to_string(int t) {
    static const char* names[] = {
        "1m","2m","3m","4m","5m","6m","7m","8m","9m",
        "1p","2p","3p","4p","5p","6p","7p","8p","9p",
        "1s","2s","3s","4s","5s","6s","7s","8s","9s",
        "Ew","Sw","Ww","Nw","Hk","Ht","Ch"
    };
    if (t < 0 || t >= kNumTileTypes) return "??";
    return names[t];
}

std::string tile_to_string(int tile_id) {
    if (tile_id < 0 || tile_id >= kNumTiles) return "??";
    std::string s = tile_type_to_string(tile_type(tile_id));
    if (is_red_dora(tile_id)) s += "r";
    return s;
}

} // namespace mahjong
