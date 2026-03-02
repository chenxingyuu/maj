#include "player.h"
#include <algorithm>

namespace mahjong {

bool Player::is_menzen() const {
    for (auto& m : melds) {
        if (m.is_open()) return false;
    }
    return true;
}

int Player::open_meld_count() const {
    int c = 0;
    for (auto& m : melds) {
        if (m.is_open()) c += 1;
    }
    return c;
}

void Player::add_tile(int tile_id) {
    hand.add(tile_type(tile_id));
    hand_tiles.push_back(tile_id);
    drawn_tile_ = tile_id;
}

void Player::remove_tile(int tile_id) {
    hand.remove(tile_type(tile_id));
    auto it = std::find(hand_tiles.begin(), hand_tiles.end(), tile_id);
    if (it != hand_tiles.end()) hand_tiles.erase(it);
}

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
}

} // namespace mahjong
