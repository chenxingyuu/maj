#pragma once
#include <cstdint>
#include <array>

namespace mahjong {

enum class MeldType : uint8_t {
    Chi,
    Pon,
    Minkan,
    Ankan,
    Kakan,
};

struct Meld {
    MeldType type;
    std::array<uint8_t, 4> tiles{};
    uint8_t tile_count = 0;
    uint8_t from_who = 0;   // relative: 0=self, 1=shimocha(right), 2=toimen(across), 3=kamicha(left)
    uint8_t called_tile = 0;

    bool is_open() const { return type != MeldType::Ankan; }
    bool is_kan() const {
        return type == MeldType::Minkan || type == MeldType::Ankan || type == MeldType::Kakan;
    }

    int first_tile_type() const;
};

} // namespace mahjong
