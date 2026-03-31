#include <gtest/gtest.h>

#include <algorithm>
#include <numeric>
#include <random>
#include <vector>

#include "game.h"
#include "hand.h"
#include "rule_config.h"
#include "score.h"
#include "tile.h"
#include "yaku.h"

using namespace mahjong;

TEST(RuleConfigTest, StartingPoints) {
    RuleConfig cfg;
    cfg.starting_points = 30000;
    Game g(42, cfg);
    g.reset();
    auto scores = g.get_scores();
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(scores[i], 30000);
    }
}

TEST(RuleConfigTest, RedDoraCountSwitch) {
    RuleConfig cfg;
    cfg.num_red_man = 0;
    Game g(cfg);
    g.reset();

    // 5m tile_id = 4*4 + tile_index(0..3) ; default red uses index 0..N-1.
    // Existing engine expectation: tile_id 16 == "5m" index 0.
    EXPECT_FALSE(g.is_red_dora(16));
    // Next indices should also be non-red with num_red_man=0.
    EXPECT_FALSE(g.is_red_dora(17));
    EXPECT_FALSE(g.is_red_dora(18));
}

TEST(RuleConfigTest, DoubleYakumanToggle) {
    // Big four winds (大四喜) is treated as han>=26 double yakuman category in yaku.cpp.
    Hand h;
    // East/South/West/North triplets + 1m pair.
    h.add(kEast); h.add(kEast); h.add(kEast);
    h.add(kSouth); h.add(kSouth); h.add(kSouth);
    h.add(kWest); h.add(kWest); h.add(kWest);
    h.add(kNorth); h.add(kNorth); h.add(kNorth);
    h.add(0); h.add(0); // 1m pair (tile_type 0)
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_type = WinType::Tsumo;
    ctx.win_tile = kEast;
    ctx.is_menzen = true;
    ctx.round_wind = 0;
    ctx.seat_wind = 0;

    BestYakuResult best = find_best_yaku(h, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);

    auto expected_yakuman_count = [](const RuleConfig& cfg, const BestYakuResult& b) {
        int yakuman_cnt = 0;
        for (const auto& yr : b.eval.yakus) {
            if (!yr.is_yakuman) continue;
            if (yr.han >= 26) yakuman_cnt += cfg.allow_double_yakuman ? 2 : 1;
            else yakuman_cnt += 1;
        }
        if (!cfg.allow_multiple_yakuman && yakuman_cnt > 0) yakuman_cnt = 1;
        return yakuman_cnt;
    };

    RuleConfig allow_double;
    allow_double.allow_double_yakuman = true;
    allow_double.allow_multiple_yakuman = true;
    ScoreResult sr_double = calculate_score(best, ctx, /*is_dealer=*/false, /*honba=*/0, /*riichi_sticks=*/0, allow_double);
    EXPECT_TRUE(sr_double.is_yakuman);
    EXPECT_EQ(sr_double.yakuman_count, expected_yakuman_count(allow_double, best));

    RuleConfig no_double;
    no_double.allow_double_yakuman = false;
    no_double.allow_multiple_yakuman = true;
    ScoreResult sr_single = calculate_score(best, ctx, /*is_dealer=*/false, /*honba=*/0, /*riichi_sticks=*/0, no_double);
    EXPECT_TRUE(sr_single.is_yakuman);
    EXPECT_EQ(sr_single.yakuman_count, expected_yakuman_count(no_double, best));

    // allow_double=false 必须让役满单位数变少或保持不变。
    EXPECT_LE(sr_single.yakuman_count, sr_double.yakuman_count);

    RuleConfig no_multiple_but_double_allowed;
    no_multiple_but_double_allowed.allow_double_yakuman = true;
    no_multiple_but_double_allowed.allow_multiple_yakuman = false;
    ScoreResult sr_capped = calculate_score(best, ctx, /*is_dealer=*/false, /*honba=*/0, /*riichi_sticks=*/0, no_multiple_but_double_allowed);
    EXPECT_TRUE(sr_capped.is_yakuman);
    EXPECT_EQ(sr_capped.yakuman_count, 1);
}

TEST(RuleConfigTest, FourWindsDrawIntegration) {
    // Four winds draw (四風連打) is triggered when all four players' first discards
    // are winds of the same wind type, within the "first turns & uninterrupted" window.
    RuleConfig cfg;
    cfg.enable_four_wind_draw = true;
    cfg.enable_four_riichi_draw = false;
    cfg.enable_triple_ron_draw = false;

    const int target_wind = kEast;

    std::vector<int> wall(136);
    std::iota(wall.begin(), wall.end(), 0);

    bool found = false;
    std::mt19937 rng(12345);

    // Try multiple random walls until the forced draw condition is hit.
    for (int attempt = 0; attempt < 200 && !found; attempt++) {
        std::shuffle(wall.begin(), wall.end(), rng);

        Game g(static_cast<uint64_t>(attempt + 1), cfg);
        g.reset_with_wall(wall);

        int steps = 0;
        const int max_steps = 600;

        while (!g.is_game_over() && steps < max_steps) {
            auto actions = g.legal_actions();
            if (actions.empty()) break;

            Action chosen = actions[0];
            // In call-resolution stage, Pass is available; prefer it to avoid interrupts.
            for (const auto& a : actions) {
                if (a.type == ActionType::Pass) {
                    chosen = a;
                    break;
                }
            }

            // If we are discarding, prefer discarding the target wind tile type.
            if (chosen.type != ActionType::Pass) {
                bool picked = false;
                for (const auto& a : actions) {
                    if (a.type == ActionType::Discard && tile_type(a.tile) == target_wind) {
                        chosen = a;
                        picked = true;
                        break;
                    }
                }
                if (!picked) chosen = actions[0];
            }

            auto res = g.step(chosen);
            steps++;

            if (res.round_over && res.round_result.is_draw) {
                if (res.round_result.draw_type == "四風連打") {
                    found = true;
                }
                break;
            }

            if (res.round_over && !res.round_result.is_draw) {
                break;
            }
        }
    }

    EXPECT_TRUE(found);
}

