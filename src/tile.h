#pragma once
#include <cstdint>
#include <string>

namespace mahjong {

constexpr int kNumTileTypes = 34;
constexpr int kNumTiles = 136;
constexpr int kTilesPerType = 4;

constexpr int kManStart = 0;
constexpr int kPinStart = 9;
constexpr int kSouStart = 18;
constexpr int kWindStart = 27;
constexpr int kDragonStart = 31;

constexpr int kEast = 27;
constexpr int kSouth = 28;
constexpr int kWest = 29;
constexpr int kNorth = 30;
constexpr int kHaku = 31;
constexpr int kHatsu = 32;
constexpr int kChun = 33;

inline int tile_type(int tile_id) { return tile_id / kTilesPerType; }
inline int tile_index(int tile_id) { return tile_id % kTilesPerType; }
inline int make_tile_id(int type, int index) { return type * kTilesPerType + index; }

inline bool is_man(int t) { return t >= kManStart && t < kPinStart; }
inline bool is_pin(int t) { return t >= kPinStart && t < kSouStart; }
inline bool is_sou(int t) { return t >= kSouStart && t < kWindStart; }
inline bool is_suit(int t) { return t < kWindStart; }
inline bool is_wind(int t) { return t >= kWindStart && t < kDragonStart; }
inline bool is_dragon(int t) { return t >= kDragonStart && t < kNumTileTypes; }
inline bool is_honor(int t) { return t >= kWindStart; }

inline bool is_terminal(int t) {
    if (!is_suit(t)) return false;
    int n = t % 9;
    return n == 0 || n == 8;
}

inline bool is_yaochuuhai(int t) { return is_terminal(t) || is_honor(t); }

inline bool is_green_tile(int t) {
    return t == 19 || t == 20 || t == 21 || t == 23 || t == 25 || t == kHatsu;
}

inline int suit_of(int t) {
    if (t < kPinStart) return 0;
    if (t < kSouStart) return 1;
    if (t < kWindStart) return 2;
    return -1;
}

inline int number_of(int t) {
    if (!is_suit(t)) return -1;
    return t % 9;
}

inline bool is_red_dora(int tile_id) {
    int t = tile_type(tile_id);
    return tile_index(tile_id) == 0 && (t == 4 || t == 13 || t == 22);
}

inline int dora_from_indicator(int indicator_type) {
    if (is_suit(indicator_type)) {
        int base = (indicator_type / 9) * 9;
        return base + (indicator_type % 9 + 1) % 9;
    }
    if (is_wind(indicator_type)) {
        return kWindStart + (indicator_type - kWindStart + 1) % 4;
    }
    return kDragonStart + (indicator_type - kDragonStart + 1) % 3;
}

std::string tile_type_to_string(int t);
std::string tile_to_string(int tile_id);

constexpr int kYaochuuTypes[] = {0, 8, 9, 17, 18, 26, 27, 28, 29, 30, 31, 32, 33};
constexpr int kNumYaochuu = 13;

} // namespace mahjong
