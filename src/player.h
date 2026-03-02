#pragma once
#include "tile.h"
#include "hand.h"
#include "meld.h"
#include <vector>

namespace mahjong {

struct Player {
    Hand hand;
    std::vector<int> hand_tiles;   // tile_ids in hand
    std::vector<Meld> melds;
    std::vector<int> discards;     // tile_ids discarded (river)
    std::vector<bool> tsumogiri;   // was each discard tsumogiri?
    std::vector<bool> after_riichi; // was each discard after riichi?

    int score = 25000;
    int seat_wind = 0;  // 0=East,1=South,2=West,3=North

    bool riichi = false;
    bool double_riichi = false;
    bool ippatsu = false;
    int riichi_discard_index = -1;

    bool is_menzen() const;
    int open_meld_count() const;

    void add_tile(int tile_id);
    void remove_tile(int tile_id);

    void reset_for_round();

    int drawn_tile() const { return drawn_tile_; }
    void set_drawn_tile(int t) { drawn_tile_ = t; }

private:
    int drawn_tile_ = -1;
};

} // namespace mahjong
