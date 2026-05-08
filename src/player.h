#pragma once
#include "tile.h"
#include "hand.h"
#include "meld.h"
#include <vector>

// 单个玩家在一局对局中的状态：手牌、副露、牌河、得分与立直信息等。
namespace mahjong {

struct Player {
    // 手牌的牌种分布（用于向听/役判定等逻辑）。
    Hand hand;
    // 手牌中具体的牌 ID 列表（用于吃碰杠操作、Python 观测等）。
    std::vector<int> hand_tiles;   // tile_ids in hand
    // 已经公开的副露（吃/碰/杠）。
    std::vector<Meld> melds;
    // 牌河中的打出牌（丢弃的 tile_id）。
    std::vector<int> discards;     // tile_ids discarded (river)
    // 每次丢弃是否为摸切（true=摸切，false=手出）。
    std::vector<bool> tsumogiri;   // was each discard tsumogiri?
    // 每次丢弃是否发生在立直之后（用于一发等判定）。
    std::vector<bool> after_riichi; // was each discard after riichi?

    // 当前持有的点数。
    int score = 25000;
    // 自风：0=东,1=南,2=西,3=北。
    int seat_wind = 0;  // 0=East,1=South,2=West,3=North

    // 立直相关状态。
    bool riichi = false;  // 是否立直
    bool double_riichi = false;  // 是否双立直
    bool ippatsu = false;  // 是否一发
    // 宣言立直时的打牌索引，用于一发/里宝等判定。
    int riichi_discard_index = -1;

    // 同巡振聴：本巡对河见送（可荣和但选择 Pass）后，直到下次自摸前不可荣和。
    bool furiten_same_turn = false;
    // 立直振聴：立直后对河见送后，本局内不可荣和（仅可自摸和了）。
    bool furiten_riichi_ron = false;

    // 是否门前清（没有任何明副露）。
    bool is_menzen() const;
    // 当前明副露数量（吃/碰/明杠/加杠）。
    int open_meld_count() const;

    // 在手牌中加入/移除一张具体牌 ID。
    void add_tile(int tile_id);
    void remove_tile(int tile_id);

    // 开始新一局前重置本家状态（手牌、牌河、副露等）。
    void reset_for_round();

    // 最近一次摸到的牌 ID（未打出前可用）。
    int drawn_tile() const { return drawn_tile_; }
    void set_drawn_tile(int t) { drawn_tile_ = t; }

private:
    int drawn_tile_ = -1;
};

} // namespace mahjong
