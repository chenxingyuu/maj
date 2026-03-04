#include "meld.h"
#include "tile.h"

namespace mahjong {

// 取得该副露中最小的牌种类 ID，用于判断顺子、同花色等。
int Meld::first_tile_type() const {
    if (tile_count == 0) return -1;
    int min_type = tile_type(tiles[0]);
    for (int i = 1; i < tile_count; i++) {
        int t = tile_type(tiles[i]);
        if (t < min_type) min_type = t;
    }
    return min_type;
}

} // namespace mahjong
