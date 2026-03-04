#pragma once
#include <cstdint>
#include <vector>
#include <string>

// 玩家在一局麻将中的动作表示（打牌、吃、碰、杠、立直、自摸、荣和等）。
namespace mahjong {

// 动作类型：
// - Discard     : 打出一张牌
// - Chi / Pon   : 吃 / 碰
// - Ankan       : 暗杠
// - Minkan      : 明杠
// - Kakan       : 加杠（先碰后补杠）
// - Riichi      : 立直宣言（同时打一张牌）
// - Tsumo / Ron : 自摸 / 荣和
// - Pass        : 过（对他人牌不回应）
// - Kyushukyuhai: 九种九牌流局宣言
// - Nuki        : 拔北（为三人麻将预留）
enum class ActionType : uint8_t {
    Discard,
    Chi,
    Pon,
    Ankan,
    Minkan,
    Kakan,
    Riichi,
    Tsumo,
    Ron,
    Pass,
    Kyushukyuhai,
    Nuki,  // reserved for 3-player
};

struct Action {
    // 动作类型。
    ActionType type = ActionType::Pass;
    // 主要关联的牌：
    // - 打牌/吃/碰/明杠/加杠/立直：对应的 tile_id
    // - 其他动作（自摸/荣和/过/九种九牌等）：通常为 -1
    int tile = -1;          // tile_id for discard/call target
    // 用于补充模式信息的牌种类：
    // - 暗杠：表示被杠的牌种类
    // - 吃：表示以哪张牌为起点的顺子模式等
    int target = -1;        // tile_type for chi consume pattern, etc.
    // 从手牌中消耗的牌 ID，用于吃/碰/杠等。
    int consume1 = -1;      // tile_ids consumed from hand
    int consume2 = -1;

    bool operator==(const Action& o) const {
        return type == o.type && tile == o.tile && target == o.target;
    }
};

// 将动作编码为可读字符串，方便调试与日志。
std::string action_to_string(const Action& a);

} // namespace mahjong
