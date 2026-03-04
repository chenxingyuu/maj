#pragma once
#include <cstdint>
#include <array>

// 面子/副露（吃、碰、杠）相关的数据结构。
namespace mahjong {

// 副露的类型：
// - Chi   : 吃（顺子）
// - Pon   : 碰（刻子）
// - Minkan: 明杠（从他人处杠牌）
// - Ankan : 暗杠（手牌中 4 张自己杠）
// - Kakan : 加杠（先碰后补杠）
enum class MeldType : uint8_t {
    Chi,
    Pon,
    Minkan,
    Ankan,
    Kakan,
};

struct Meld {
    // 副露的类型。
    MeldType type;
    // 构成该副露的具体牌 ID（最多 4 张）。
    std::array<uint8_t, 4> tiles{};
    // 实际使用的牌张数（吃/碰为 3，杠为 4）。
    uint8_t tile_count = 0;
    // 副露是从哪家获得：0=自己，1=下家，2=对家，3=上家。
    // 自己为 0 通常用于暗杠或加杠。
    uint8_t from_who = 0;   // relative: 0=self, 1=shimocha(right), 2=toimen(across), 3=kamicha(left)
    // 被吃/被碰/被杠的那一张牌在 tiles 中的索引。
    uint8_t called_tile = 0;

    // 是否为明副露（暗杠以外都视为明）。
    bool is_open() const { return type != MeldType::Ankan; }
    // 是否为杠（包括明杠、暗杠、加杠）。
    bool is_kan() const {
        return type == MeldType::Minkan || type == MeldType::Ankan || type == MeldType::Kakan;
    }

    // 返回该副露中最小的牌种类 ID，用于顺子判断等。
    int first_tile_type() const;
};

} // namespace mahjong
