#include "player.h"
#include <algorithm>

// 玩家状态相关的辅助方法实现。
namespace mahjong {

// 是否门前清（没有任何明副露）。
bool Player::is_menzen() const {
    for (auto& m : melds) {
        if (m.is_open()) return false;
    }
    return true;
}

// 当前明副露数量（吃/碰/明杠/加杠）。
int Player::open_meld_count() const {
    int c = 0;
    for (auto& m : melds) {
        if (m.is_open()) c += 1;
    }
    return c;
}

// 在手牌中加入/移除一张具体牌 ID。
void Player::add_tile(int tile_id) {
    hand.add(tile_type(tile_id));
    hand_tiles.push_back(tile_id);
    drawn_tile_ = tile_id;
}

// 在手牌中移除一张具体牌 ID。
void Player::remove_tile(int tile_id) {
    hand.remove(tile_type(tile_id));
    auto it = std::find(hand_tiles.begin(), hand_tiles.end(), tile_id);
    if (it != hand_tiles.end()) hand_tiles.erase(it);
}

// 开始新一局前重置本家状态（手牌、牌河、副露等）。
void Player::reset_for_round() {
    hand.clear();
    hand_tiles.clear();
    melds.clear();
    discards.clear();
    tsumogiri.clear();
    after_riichi.clear();
    riichi = false;
    double_riichi = false;
    ippatsu = false;
    riichi_discard_index = -1;
    drawn_tile_ = -1;
    furiten_same_turn = false;
    furiten_riichi_ron = false;
}

} // namespace mahjong
