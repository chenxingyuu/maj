#include <gtest/gtest.h>
#include <iostream>
#include "tile.h"
#include "yaku.h"

using namespace mahjong;

static Hand make_hand(std::initializer_list<int> types) {
    Hand h;
    for (int t : types) h.add(t);
    return h;
}

// 检查役种列表中是否包含指定役；tile_type >= 0 时用于役牌/場風/自風（与 yaku_name 生成名一致）。
static bool has_yaku(const std::vector<YakuResult>& yakus, Yaku y, int tile_type = -1) {
    std::string expected = yaku_name(y);
    if (tile_type >= 0)
        expected += ":" + tile_type_to_string(tile_type);
    for (const auto& r : yakus) {
        if (r.name == expected) return true;
    }
    return false;
}

// 调试用：打印手牌、和牌方式以及命中的全部役种。
static void debug_print_hand_yakus(const char* label,
                                   const Hand& h,
                                   const BestYakuResult& best,
                                   const WinContext& ctx) {
    std::cout << "[" << label << "] hand = " << h.to_string() << std::endl;
    std::cout << "[" << label << "] win_type="
              << (ctx.win_type == WinType::Tsumo ? "Tsumo" : "Ron")
              << " win_tile=" << ((ctx.win_tile >= 0 && ctx.win_tile < kNumTileTypes)
                                   ? tile_type_to_string(ctx.win_tile)
                                   : std::string("unknown"))
              << " round_wind=" << tile_type_to_string(kWindStart + ctx.round_wind)
              << " seat_wind=" << tile_type_to_string(kWindStart + ctx.seat_wind)
              << std::endl;
    std::cout << "[" << label << "] yakus:";
    for (const auto& y : best.eval.yakus) {
        std::cout << " " << y.name << "(" << y.han;
        if (y.is_yakuman) std::cout << ",yakuman";
        std::cout << ")";
    }
    std::cout << std::endl;
}

// 测试平和。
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
    debug_print_hand_yakus("Pinfu", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Pinfu));
}

// 测试断么九。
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
    debug_print_hand_yakus("Tanyao", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Tanyao));
}

// 测试对对和。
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
    debug_print_hand_yakus("Toitoi", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Toitoi));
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
    debug_print_hand_yakus("Chinitsu", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Chinitsu));
}

// 国士无双（非十三面待ち）：win_tile 选择某个单张，而对子在其它牌上。
TEST(YakuTest, Kokushi) {
    Hand h;
    for (int i = 0; i < kNumYaochuu; i++) {
        h.add(kYaochuuTypes[i]);
    }
    h.add(0); // extra 1m, pair is 1m
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = kYaochuuTypes[1]; // 例如 9m：手里只有 1 张 -> 非十三面待ち
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Kokushi", h, best, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Kokushi));
    EXPECT_TRUE(best.is_kokushi);
}

// 国士无双十三面待ち：win_tile 选择成对子那一张。
TEST(YakuTest, Kokushi13) {
    Hand h;
    for (int i = 0; i < kNumYaochuu; i++) {
        h.add(kYaochuuTypes[i]);
    }
    h.add(0); // extra 1m
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 0; // 1m：在最终手牌中是 2 张 -> 十三面待ち判定
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Kokushi13", h, best, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Kokushi13));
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
    debug_print_hand_yakus("Chiitoitsu", h, best, ctx);
    EXPECT_TRUE(best.is_chiitoitsu);
    EXPECT_GE(best.eval.total_han, 2);
}

// 测试立直。
TEST(YakuTest, Riichi) {
    Hand h = make_hand({0,1,2, 3,4,5, 6,7,8, 9,10,11, 18,18});
    WinContext ctx;
    ctx.win_tile = 18;
    ctx.win_type = WinType::Ron;
    ctx.is_menzen = true;
    ctx.is_riichi = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Riichi", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Riichi));
}

// 役牌（龙牌）：白白白
TEST(YakuTest, YakuhaiDragon) {
    // 123m 456m 789m 白白白 55p
    Hand h = make_hand({0,1,2, 3,4,5, 6,7,8, 31,31,31, 13,13});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 13;                // 5p
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;
    ctx.round_wind = 0;
    ctx.seat_wind = 1;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("YakuhaiDragon", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Yakuhai, kHaku));
}

// 役牌（场风 + 自风）：用不含役满的手牌，确保会走到场风/自风判定
// 111m 234m EEE SSS 55p（东刻+南刻，无四暗刻，引擎不会在役满处提前 return）
TEST(YakuTest, YakuhaiRoundAndSeatWind) {
    Hand h = make_hand({0,0,0, 1,2,3, kEast,kEast,kEast, kSouth,kSouth,kSouth, 13,13});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 13;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;
    ctx.round_wind = 0;   // 东场 -> 东刻为场风
    ctx.seat_wind = 1;    // 南家 -> 南刻为自风

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("YakuhaiRoundAndSeatWind", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::RoundWind, kWindStart + ctx.round_wind));
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::SeatWind, kWindStart + ctx.seat_wind));
}

// 一盃口：同花色两个完全相同的顺子
TEST(YakuTest, Iipeikou) {
    // 123m 123m 456m 789m 55p
    Hand h = make_hand({0,1,2, 0,1,2, 3,4,5, 6,7,8, 13,13});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 13;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Iipeikou", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Iipeikou));
}

// 二盃口：同花色两个一盃口
TEST(YakuTest, Ryanpeikou) {
    // 123m 123m 456m 456m 55p
    Hand h = make_hand({0,1,2, 0,1,2, 3,4,5, 3,4,5, 13,13});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 5;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Ryanpeikou", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Ryanpeikou));
}

// 三色同顺：三门花色中相同数字的顺子
TEST(YakuTest, SanshokuDoujun) {
    // 123m 123p 123s 456m 55p
    Hand h = make_hand({0,1,2, 9,10,11, 18,19,20, 3,4,5, 13,13});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 13;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("SanshokuDoujun", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::SanshokuDoujun));
}

// 一气通贯：同一花色 123/456/789
TEST(YakuTest, Ikkitsuukan) {
    // 123m 456m 789m 111p 22p
    Hand h = make_hand({0,1,2, 3,4,5, 6,7,8, 9,9,9, 10,10});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 10;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Ikkitsuukan", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Ikkitsuukan));
}

// 三暗刻：三个暗刻
TEST(YakuTest, Sanankou) {
    // 111m 222m 111p 456m 55p
    Hand h = make_hand({0,0,0, 1,1,1, 9,9,9, 3,4,5, 13,13});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 13;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Sanankou", h, best, ctx);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Sanankou));
}

// 大三元：三种三元牌刻子
TEST(YakuTest, Daisangen) {
    // 白白白 發發發 中中中 123m 22p
    Hand h = make_hand({31,31,31, 32,32,32, 33,33,33, 0,1,2, 10,10});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 10;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Daisangen", h, best, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Daisangen));
}

// 小四喜：三风刻 + 一风将
TEST(YakuTest, Shousuushii) {
    // EEE SSS WWW NN 123m
    Hand h = make_hand({kEast,kEast,kEast,
                        kSouth,kSouth,kSouth,
                        kWest,kWest,kWest,
                        kNorth,kNorth,
                        0,1,2});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 0;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Shousuushii", h, best, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Shousuushii));
}

// 大四喜：四风刻
TEST(YakuTest, Daisuushii) {
    // EEE SSS WWW NNN 11m
    Hand h = make_hand({kEast,kEast,kEast,
                        kSouth,kSouth,kSouth,
                        kWest,kWest,kWest,
                        kNorth,kNorth,kNorth,
                        0,0});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 0;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Daisuushii", h, best, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Daisuushii));
}

// 清老头：全部由数牌的幺九牌组成
TEST(YakuTest, Chinroutou) {
    // 111m 999m 111p 111s 99s
    Hand h = make_hand({0,0,0, 8,8,8, 9,9,9, 18,18,18, 26,26});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 26;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Chinroutou", h, best, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Chinroutou));
}

// 緑一色：全部由绿牌（23468索 + 發）组成
TEST(YakuTest, Ryuisou) {
    // 222s 333s 666s 888s 發發
    Hand h = make_hand({19,19,19, 20,20,20, 23,23,23, 25,25,25, 32,32});
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    ctx.win_tile = 32;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Ryuisou", h, best, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Ryuuiisou));
}

// 九莲宝灯（非纯正）
TEST(YakuTest, Chuurenpoutou) {
    Hand h;
    // 万子：1m x4, 2-8m 各1张, 9m x3
    h.add(0); h.add(0); h.add(0); h.add(0);          // 1m x4
    h.add(1); h.add(2); h.add(3); h.add(4);         // 2m-5m
    h.add(5); h.add(6); h.add(7);                   // 6m-8m
    h.add(8); h.add(8); h.add(8);                   // 9m x3
    EXPECT_EQ(h.total(), 14);
    EXPECT_TRUE(h.is_agari());

    WinContext ctx;
    // 选择 9m 作为和牌，额外牌在 1m，触发普通九莲宝灯
    ctx.win_tile = 8;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    auto best = find_best_yaku(h, ctx);
    debug_print_hand_yakus("Chuurenpoutou", h, best, ctx);
    EXPECT_TRUE(best.eval.has_yakuman);
    EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::ChuurenPoutou));
}

// 天和 / 地和 以及部分场况役（岭上 / 海底 / 河底）
TEST(YakuTest, TenhouChiihouAndSituationalYaku) {
    Hand h = make_hand({0,1,2, 3,4,5, 6,7,8, 9,10,11, 18,18});
    EXPECT_TRUE(h.is_agari());

    // 天和
    {
        WinContext ctx;
        ctx.win_tile = 18;
        ctx.win_type = WinType::Tsumo;
        ctx.is_menzen = true;
        ctx.is_tenhou = true;
        auto best = find_best_yaku(h, ctx);
        debug_print_hand_yakus("Tenhou", h, best, ctx);
        EXPECT_TRUE(best.eval.has_yakuman);
        EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Tenhou));
    }

    // 地和（役满，判定后直接 return，不会同时加岭上/海底）
    {
        WinContext ctx;
        ctx.win_tile = 18;
        ctx.win_type = WinType::Tsumo;
        ctx.is_menzen = true;
        ctx.is_chiihou = true;
        auto best = find_best_yaku(h, ctx);
        debug_print_hand_yakus("Chiihou", h, best, ctx);
        EXPECT_TRUE(best.eval.has_yakuman);
        EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Chiihou));
    }

    // 岭上开花（单独测，不与地和同局）
    {
        WinContext ctx;
        ctx.win_tile = 18;
        ctx.win_type = WinType::Tsumo;
        ctx.is_menzen = true;
        ctx.is_rinshan = true;

        auto best = find_best_yaku(h, ctx);
        debug_print_hand_yakus("Rinshan", h, best, ctx);
        EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::RinshanKaihou));
    }

    // 海底摸月（自摸时）
    {
        WinContext ctx;
        ctx.win_tile = 18;
        ctx.win_type = WinType::Tsumo;
        ctx.is_menzen = true;
        ctx.is_haitei = true;
        auto best = find_best_yaku(h, ctx);
        debug_print_hand_yakus("Haitei", h, best, ctx);
        EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Haitei));
    }

    // 河底捞鱼（荣和）
    {
        WinContext ctx;
        ctx.win_tile = 18;
        ctx.win_type = WinType::Ron;
        ctx.is_menzen = true;
        ctx.is_houtei = true;
        auto best = find_best_yaku(h, ctx);
        debug_print_hand_yakus("Houtei", h, best, ctx);
        EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Houtei));
    }
}

// BUGS.md H-1：海底摸月 / 河底捞鱼 在同一和牌上互斥。
// build_win_context 当前会因 wall 空而同时设置两个 flag，导致 Tsumo 时多加一番"河底"
// 或 Ron 时多加一番"海底"。yaku 评估侧应当按 win_type 自我守护：Tsumo 只允许 Haitei，
// Ron 只允许 Houtei，即使两个 flag 都被错误置位也不应同时计入。
TEST(YakuTest, HaiteiHouteiMutuallyExclusive) {
    // 完整闭手：1m2m3m 4m5m6m 7m8m9m 1p2p3p 1s1s。
    Hand h = make_hand({0,1,2, 3,4,5, 6,7,8, 9,10,11, 18,18});
    EXPECT_TRUE(h.is_agari());

    // Tsumo：即便上游错误把 is_houtei 也置 true，结果也只能拿到海底，不应有河底。
    {
        WinContext ctx;
        ctx.win_tile = 18;
        ctx.win_type = WinType::Tsumo;
        ctx.is_menzen = true;
        ctx.is_haitei = true;
        ctx.is_houtei = true;

        auto best = find_best_yaku(h, ctx);
        debug_print_hand_yakus("HaiteiHouteiTsumo", h, best, ctx);
        EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Haitei));
        EXPECT_FALSE(has_yaku(best.eval.yakus, Yaku::Houtei));
    }

    // Ron：对称地，即便 is_haitei 也是 true，也只能拿到河底。
    {
        WinContext ctx;
        ctx.win_tile = 18;
        ctx.win_type = WinType::Ron;
        ctx.is_menzen = true;
        ctx.is_haitei = true;
        ctx.is_houtei = true;

        auto best = find_best_yaku(h, ctx);
        debug_print_hand_yakus("HaiteiHouteiRon", h, best, ctx);
        EXPECT_FALSE(has_yaku(best.eval.yakus, Yaku::Haitei));
        EXPECT_TRUE(has_yaku(best.eval.yakus, Yaku::Houtei));
    }
}
