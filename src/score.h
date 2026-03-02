#pragma once
#include "yaku.h"

namespace mahjong {

struct ScoreResult {
    int han = 0;
    int fu = 0;
    int base_points = 0;
    int total_points = 0;
    bool is_yakuman = false;
    int yakuman_count = 0;
    std::string limit_name;

    // Point distribution: who pays how much
    // For tsumo: each non-dealer pays ko_payment, dealer pays oya_payment
    // For ron: loser pays total_points
    int ko_payment = 0;
    int oya_payment = 0;
};

int calculate_fu(const Hand& hand, const WinDecomposition& dec,
                 const WinContext& ctx, WaitType wait);

int calculate_base_points(int han, int fu);

ScoreResult calculate_score(const BestYakuResult& yaku_result,
                            const WinContext& ctx,
                            bool is_dealer,
                            int honba, int riichi_sticks);

int round_up_100(int points);

} // namespace mahjong
