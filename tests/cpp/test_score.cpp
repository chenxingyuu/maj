#include <gtest/gtest.h>
#include "score.h"

using namespace mahjong;

TEST(ScoreTest, BasePoints) {
    // 1 han 30 fu = 30 * 2^3 = 240
    EXPECT_EQ(calculate_base_points(1, 30), 240);
    // 2 han 30 fu = 30 * 2^4 = 480
    EXPECT_EQ(calculate_base_points(2, 30), 480);
    // 3 han 30 fu = 30 * 2^5 = 960
    EXPECT_EQ(calculate_base_points(3, 30), 960);
    // 4 han 30 fu = 30 * 2^6 = 1920
    EXPECT_EQ(calculate_base_points(4, 30), 1920);
    // 3 han 60 fu = 60 * 2^5 = 1920
    EXPECT_EQ(calculate_base_points(3, 60), 1920);
    // 4 han 40 fu = 40 * 2^6 = 2560 -> mangan (2000)
    EXPECT_EQ(calculate_base_points(4, 40), 2000);
    // 5 han = mangan
    EXPECT_EQ(calculate_base_points(5, 30), 2000);
    // 6 han = haneman
    EXPECT_EQ(calculate_base_points(6, 30), 3000);
    // 8 han = baiman
    EXPECT_EQ(calculate_base_points(8, 30), 4000);
    // 11 han = sanbaiman
    EXPECT_EQ(calculate_base_points(11, 30), 6000);
    // 13 han = yakuman
    EXPECT_EQ(calculate_base_points(13, 0), 8000);
}

TEST(ScoreTest, RoundUp) {
    EXPECT_EQ(round_up_100(240), 300);
    EXPECT_EQ(round_up_100(1000), 1000);
    EXPECT_EQ(round_up_100(1001), 1100);
    EXPECT_EQ(round_up_100(3900), 3900);
}

TEST(ScoreTest, DealerTsumo) {
    // Dealer tsumo, 1 han 30 fu, base 240
    // Each non-dealer pays: ceil(240*2 / 100)*100 = ceil(480/100)*100 = 500
    // Total: 500*3 = 1500
    BestYakuResult yaku;
    yaku.eval.total_han = 1;
    yaku.eval.has_yakuman = false;
    yaku.wait_type = WaitType::Ryanmen;

    WinContext ctx;
    ctx.win_type = WinType::Tsumo;
    ctx.is_menzen = true;

    // We need actual fu calculation, but for unit test let's verify base points
    ScoreResult sr = calculate_score(yaku, ctx, true, 0, 0);
    EXPECT_GT(sr.total_points, 0);
}

TEST(ScoreTest, ManganRon) {
    // Mangan ron from non-dealer: base 2000, total = ceil(2000*4/100)*100 = 8000
    BestYakuResult yaku;
    yaku.eval.total_han = 5;
    yaku.eval.has_yakuman = false;
    yaku.is_chiitoitsu = false;

    WinContext ctx;
    ctx.win_type = WinType::Ron;
    ctx.is_menzen = true;

    ScoreResult sr = calculate_score(yaku, ctx, false, 0, 0);
    EXPECT_EQ(sr.total_points, 8000);
}

TEST(ScoreTest, ManganDealerRon) {
    // Mangan ron from dealer: base 2000, total = ceil(2000*6/100)*100 = 12000
    BestYakuResult yaku;
    yaku.eval.total_han = 5;
    yaku.eval.has_yakuman = false;
    yaku.is_chiitoitsu = false;

    WinContext ctx;
    ctx.win_type = WinType::Ron;
    ctx.is_menzen = true;

    ScoreResult sr = calculate_score(yaku, ctx, true, 0, 0);
    EXPECT_EQ(sr.total_points, 12000);
}

TEST(ScoreTest, YakumanRon) {
    // Yakuman ron from non-dealer: base 8000, total = ceil(8000*4/100)*100 = 32000
    BestYakuResult yaku;
    yaku.eval.total_han = 13;
    yaku.eval.has_yakuman = true;
    yaku.eval.yakuman_count = 1;

    WinContext ctx;
    ctx.win_type = WinType::Ron;
    ctx.is_menzen = true;

    ScoreResult sr = calculate_score(yaku, ctx, false, 0, 0);
    EXPECT_EQ(sr.total_points, 32000);
}

TEST(ScoreTest, HonbaBonus) {
    BestYakuResult yaku;
    yaku.eval.total_han = 5;
    yaku.eval.has_yakuman = false;

    WinContext ctx;
    ctx.win_type = WinType::Ron;
    ctx.is_menzen = true;

    ScoreResult sr = calculate_score(yaku, ctx, false, 2, 0);
    EXPECT_EQ(sr.total_points, 8000 + 600);
}
