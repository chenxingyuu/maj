#pragma once

// RuleConfig stores configurable Riichi Mahjong rule parameters.
// Defaults are chosen to match the current engine's hardcoded behavior.
namespace mahjong {

struct RuleConfig {
    // --- Game structure ---
    // Initial score for each player at the start of a whole game/round reset.
    int starting_points = 25000;

    // Game end when round_wind_ >= round_wind_limit.
    // round_wind_ == 2 corresponds to the default East+South half-hanchan (8 rounds).
    int round_wind_limit = 2;

    // Whether game ends immediately when any player score becomes negative.
    bool end_on_negative = true;

    // --- Red dora (aka dora) ---
    // Number of red tiles for each suit's 5.
    // We interpret "red" as the physical copies with tile_index in [0, num_red_*).
    // This allows 0-4 red tiles per suit.
    int num_red_man = 1;  // 5m
    int num_red_pin = 1;  // 5p
    int num_red_sou = 1;  // 5s

    // --- Yakuman multipliers ---
    // Whether to allow multiple yakuman (e.g. double yakuman + other yakuman).
    // The current engine always supports multiple yakuman in terms of yakuman_count summation.
    bool allow_multiple_yakuman = true;

    // Whether to allow double-yakuman to count as 2 yakuman.
    // (e.g. han>=26 categories)
    bool allow_double_yakuman = true;

    // --- Draw / abort rules ---
    bool enable_four_kan_draw = true;   // Suukaikan (四槓子)
    bool enable_kyushukyuhai = true;    // 九種九牌

    // Four winds draw and four riichi draw are not implemented in the current engine,
    // but we provide config switches for them.
    bool enable_four_wind_draw = false;
    bool enable_four_riichi_draw = false;

    // Triple ron draw is not implemented yet, but we provide a config switch.
    bool enable_triple_ron_draw = false;

    // --- Scoring constants ---
    int riichi_deposit = 1000;             // 立直棒押金
    int honba_bonus = 300;                // 每本场加点（总奖金，分摊到每个放炮按 300/3 处理）
    int exhaustive_draw_penalty = 3000; // 荒牌流局听牌罚的总额
};

} // namespace mahjong

