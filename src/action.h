#pragma once
#include <cstdint>
#include <vector>
#include <string>

namespace mahjong {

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
    ActionType type = ActionType::Pass;
    int tile = -1;          // tile_id for discard/call target
    int target = -1;        // tile_type for chi consume pattern, etc.
    int consume1 = -1;      // tile_ids consumed from hand
    int consume2 = -1;

    bool operator==(const Action& o) const {
        return type == o.type && tile == o.tile && target == o.target;
    }
};

std::string action_to_string(const Action& a);

} // namespace mahjong
