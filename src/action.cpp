#include "action.h"
#include "tile.h"

namespace mahjong {

// 以紧凑的英文字符串形式描述一次动作，用于打印与调试。
std::string action_to_string(const Action& a) {
    switch (a.type) {
        case ActionType::Discard:
            return "Discard(" + tile_to_string(a.tile) + ")";
        case ActionType::Chi:
            return "Chi(" + tile_to_string(a.tile) + ")";
        case ActionType::Pon:
            return "Pon(" + tile_to_string(a.tile) + ")";
        case ActionType::Ankan:
            return "Ankan(" + tile_type_to_string(a.target) + ")";
        case ActionType::Minkan:
            return "Minkan(" + tile_to_string(a.tile) + ")";
        case ActionType::Kakan:
            return "Kakan(" + tile_to_string(a.tile) + ")";
        case ActionType::Riichi:
            return "Riichi(" + tile_to_string(a.tile) + ")";
        case ActionType::Tsumo:
            return "Tsumo";
        case ActionType::Ron:
            return "Ron";
        case ActionType::Pass:
            return "Pass";
        case ActionType::Kyushukyuhai:
            return "Kyushukyuhai";
        case ActionType::Nuki:
            return "Nuki";
    }
    return "Unknown";
}

} // namespace mahjong
