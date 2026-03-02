#include <gtest/gtest.h>
#include "yaku.h"

using namespace mahjong;

static Hand make_hand(std::initializer_list<int> types) {
    Hand h;
    for (int t : types) h.add(t);
    return h;
}

TEST(YakuTest, Pinfu) {
    // 123m 456m 789s 23p + 1p(win) + pair 5s
    Hand h = make_hand({0,1,2, 3,4,5, 24,25,26, 10,11, 22,22, 9});
    EXPECT_TRUE(h.is_agari());
    WinContext ctx;
    ctx.win_tile = 9; // 1p
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;
    ctx.round_wind = 0;
    ctx.seat_wind = 1;  // South (not East, so 5s pair is not yakuhai)

    auto best = find_best_yaku(h, ctx);
    bool has_pinfu = false;
    for (auto& y : best.eval.yakus) {
        if (y.name == "平和") has_pinfu = true;
    }
    EXPECT_TRUE(has_pinfu);
}

TEST(YakuTest, Tanyao) {
    // 234m 567m 345p 678s 55s
    Hand h = make_hand({1,2,3, 4,5,6, 11,12,13, 23,24,25, 22,22});
    EXPECT_TRUE(h.is_agari());
    WinContext ctx;
    ctx.win_tile = 22;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;
    ctx.round_wind = 0;
    ctx.seat_wind = 0;

    auto best = find_best_yaku(h, ctx);
    bool has_tanyao = false;
    for (auto& y : best.eval.yakus) {
        if (y.name == "断么九") has_tanyao = true;
    }
    EXPECT_TRUE(has_tanyao);
}

TEST(YakuTest, Toitoi) {
    // 111m 222p 333s EEE + NN, win_tile=East via Ron
    // Ron on koutsu makes it open -> 3 ankou, not suuankou
    Hand h = make_hand({0,0,0, 10,10,10, 20,20,20, kEast,kEast,kEast, kNorth,kNorth});
    EXPECT_TRUE(h.is_agari());
    WinContext ctx;
    ctx.win_tile = kEast;
    ctx.win_type = WinType::Ron;
    ctx.is_menzen = true;
    ctx.round_wind = 1;  // South round, so East is not round wind
    ctx.seat_wind = 1;   // South seat, so East is not seat wind

    auto best = find_best_yaku(h, ctx);
    bool has_toitoi = false;
    for (auto& y : best.eval.yakus) {
        if (y.name == "対対和") has_toitoi = true;
    }
    EXPECT_TRUE(has_toitoi);
}

TEST(YakuTest, Chinitsu) {
    // All manzu: 111m 222m 456m 789m 33m (not chuurenpoutou pattern)
    // Tiles: 0:3, 1:3, 2:2, 3:1, 4:1, 5:1, 6:1, 7:1, 8:1 = 14
    Hand h;
    h.add(0); h.add(0); h.add(0);
    h.add(1); h.add(1); h.add(1);
    h.add(2); h.add(2);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    EXPECT_EQ(h.total(), 14);
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 2;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;
    ctx.round_wind = 0;
    ctx.seat_wind = 1;

    auto best = find_best_yaku(h, ctx);
    bool has_chinitsu = false;
    for (auto& y : best.eval.yakus) {
        if (y.name == "清一色") has_chinitsu = true;
    }
    EXPECT_TRUE(has_chinitsu);
}

TEST(YakuTest, Kokushi) {
    Hand h;
    for (int i = 0; i < kNumYaochuu; i++) {
        h.add(kYaochuuTypes[i]);
    }
    h.add(0); // duplicate 1m
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 0;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(best.is_kokushi);
}

TEST(YakuTest, Chiitoitsu) {
    // 7 pairs
    Hand h = make_hand({0,0, 2,2, 4,4, 6,6, 10,10, 14,14, 20,20});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 20;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    EXPECT_TRUE(best.is_chiitoitsu);
    EXPECT_GE(best.eval.total_han, 2);
}

TEST(YakuTest, Riichi) {
    Hand h = make_hand({0,1,2, 3,4,5, 6,7,8, 9,10,11, 18,18});
    WinContext ctx;
    ctx.win_tile = 18;
    ctx.win_type = WinType::Ron;
    ctx.is_menzen = true;
    ctx.is_riichi = true;

    auto best = find_best_yaku(h, ctx);
    bool has_riichi = false;
    for (auto& y : best.eval.yakus) {
        if (y.name == "立直") has_riichi = true;
    }
    EXPECT_TRUE(has_riichi);
}
