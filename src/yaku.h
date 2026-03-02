#pragma once
#include "hand.h"
#include "meld.h"
#include "tile.h"
#include <vector>
#include <string>

namespace mahjong {

struct YakuResult {
    std::string name;
    int han;
    bool is_yakuman = false;
};

enum class WinType { Tsumo, Ron };
enum class WaitType { Ryanmen, Shanpon, Kanchan, Penchan, Tanki };

struct WinContext {
    WinType win_type = WinType::Tsumo;
    int win_tile = -1;       // tile_type of winning tile
    int round_wind = 0;      // 0=East
    int seat_wind = 0;
    bool is_menzen = true;
    bool is_riichi = false;
    bool is_double_riichi = false;
    bool is_ippatsu = false;
    bool is_rinshan = false;
    bool is_chankan = false;
    bool is_haitei = false;
    bool is_houtei = false;
    bool is_tenhou = false;
    bool is_chiihou = false;
    bool is_first_turn = false;

    std::vector<Meld> open_melds;
};

WaitType determine_wait_type(const WinDecomposition& dec, int win_tile_type);

struct YakuEvaluation {
    std::vector<YakuResult> yakus;
    int total_han = 0;
    bool has_yakuman = false;
    int yakuman_count = 0;

    void add(const std::string& name, int han, bool yakuman = false);
};

YakuEvaluation evaluate_yaku(const Hand& hand, const WinDecomposition& dec,
                             const WinContext& ctx);

YakuEvaluation evaluate_chiitoitsu_yaku(const Hand& hand, const WinContext& ctx);
YakuEvaluation evaluate_kokushi_yaku(const Hand& hand, const WinContext& ctx);

struct BestYakuResult {
    YakuEvaluation eval;
    WinDecomposition decomposition;
    WaitType wait_type = WaitType::Ryanmen;
    bool is_chiitoitsu = false;
    bool is_kokushi = false;
};

BestYakuResult find_best_yaku(const Hand& hand, const WinContext& ctx);

} // namespace mahjong
