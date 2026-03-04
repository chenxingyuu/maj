#include <gtest/gtest.h>
#include "hand.h"

using namespace mahjong;

// 测试手牌的基本操作。
TEST(HandTest, BasicOperations) {
    Hand h;
    EXPECT_EQ(h.total(), 0);
    h.add(0);
    EXPECT_EQ(h.count(0), 1);
    EXPECT_EQ(h.total(), 1);
    h.add(0);
    EXPECT_EQ(h.count(0), 2);
    h.remove(0);
    EXPECT_EQ(h.count(0), 1);
}

// 测试手牌的向听数计算。
TEST(HandTest, ShantenEmptyish) {
    Hand h;
    // 13 isolated tiles
    for (int i = 0; i < 13; i++) h.add(i);
    // kokushi: 13 unique yaochuu = shanten 0
    // but tiles 0-12 include non-yaochuu: 1-8m, 1-4p
    // yaochuu in 0-12: 0(1m), 8(9m), 9(1p) = 3 unique yaochuu
    // kokushi shanten = 13 - 3 - 0 = 10
    EXPECT_LE(h.shanten(), 8);
}

// 测试手牌的向听数计算。
TEST(HandTest, ShantenCompleteHand) {
    Hand h;
    // 123m 456m 789m 123p 11p
    h.add(0); h.add(1); h.add(2);   // 123m
    h.add(3); h.add(4); h.add(5);   // 456m
    h.add(6); h.add(7); h.add(8);   // 789m
    h.add(9); h.add(10); h.add(11); // 123p
    h.add(9); h.add(9);             // Wait, need pair. Let me fix
    // Actually 14 tiles: 123m 456m 789m 123p + pair
    // That's 12 + 2 = 14. Let me redo:
    // 123m 456m 789m 11p 23p = 14 tiles? No that's 3+3+3+2+2=13
    // We need 14 for agari check
    Hand h2;
    h2.add(0); h2.add(1); h2.add(2);   // 123m
    h2.add(3); h2.add(4); h2.add(5);   // 456m
    h2.add(6); h2.add(7); h2.add(8);   // 789m
    h2.add(9); h2.add(10); h2.add(11); // 123p
    h2.add(9);                          // 1p pair -> 13 tiles
    // shanten should be 0 (tenpai), waiting for 1p to complete pair or...
    // Actually: 123m 456m 789m 12p + 1p -> tenpai waiting 3p
    // No wait: 123m 456m 789m with 1p 1p 2p 3p
    // That's 4 mentsu + need jantai = tenpai for anything that completes
    // 123m 456m 789m 123p + extra 1p = 13 tiles
    // Decompose: 123m|456m|789m|123p|1p -> 4 mentsu + 1 isolated = need pair
    // Shanten = 0 (tenpai, waiting for 1p to form pair... but already have 2x1p)
    // Hmm, tiles: 1m,2m,3m,4m,5m,6m,7m,8m,9m,1p,1p,2p,3p = 13 tiles
    // Can decompose as: 123m 456m 789m (1p)(1p 2p 3p)
    // 1p,1p,2p,3p -> 11p 23p -> jantai + shuntsu -> 4 mentsu + 1 jantai = tenpai!
    // Actually wait, 1p 1p 2p 3p has 4 tiles. Jantai(1p) + shuntsu impossible since
    // 2p 3p alone can't form shuntsu. Need: jantai(1p) + 2p 3p = partial
    // Actually: 1p 2p 3p = shuntsu, remaining 1p = isolated
    // So: 123m 456m 789m 123p + 1p isolated = 4 mentsu + 0 jantai + 1 isolated
    // shanten = 8 - 2*4 - 0 = 0 (tenpai, waiting for 1p pair)
    EXPECT_EQ(h2.shanten(), 0);
}

// 测试手牌的向听数计算。
TEST(HandTest, ShantenTenpai) {
    Hand h;
    // Classic tenpai: 123m 456p 789s 11z + wait
    h.add(0); h.add(1); h.add(2);     // 123m
    h.add(12); h.add(13); h.add(14);  // 456p
    h.add(24); h.add(25); h.add(26);  // 789s
    h.add(kEast); h.add(kEast);       // East pair
    // 13 tiles, 3 mentsu + 1 pair + need 1 more mentsu
    // That's only 11 tiles... let me count: 3+3+3+2=11, need 2 more
    h.add(3); h.add(4); // 4m 5m -> waiting for 3m or 6m
    EXPECT_EQ(h.shanten(), 0);
}

// 测试手牌的向听数计算。
TEST(HandTest, ShantenAgari) {
    Hand h;
    // Complete hand: 123m 456m 789m 123p 11s
    h.add(0); h.add(1); h.add(2);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    h.add(9); h.add(10); h.add(11);
    h.add(18); h.add(18);
    EXPECT_EQ(h.total(), 14);
    EXPECT_EQ(h.shanten(), -1);
    EXPECT_TRUE(h.is_agari());
}

// 测试手牌的向听数计算。
TEST(HandTest, ShantenChiitoitsu) {
    Hand h;
    // 7 pairs: 11m 22m 33m 44m 55p 66p 77s
    h.add(0); h.add(0);
    h.add(1); h.add(1);
    h.add(2); h.add(2);
    h.add(3); h.add(3);
    h.add(13); h.add(13);
    h.add(14); h.add(14);
    h.add(24); h.add(24);
    EXPECT_EQ(h.total(), 14);
    EXPECT_EQ(h.shanten(), -1);
}

// 测试手牌的向听数计算。
TEST(HandTest, ShantenKokushi) {
    Hand h;
    // Kokushi: all 13 unique yaochuu + 1 duplicate
    for (int i = 0; i < kNumYaochuu; i++) {
        h.add(kYaochuuTypes[i]);
    }
    h.add(kYaochuuTypes[0]); // duplicate 1m
    EXPECT_EQ(h.total(), 14);
    EXPECT_EQ(h.shanten(), -1);
}

// 测试手牌的听牌计算。
TEST(HandTest, WaitingTiles) {
    Hand h;
    // 123m 456m 789m EE + 45p = tenpai waiting 3p or 6p
    h.add(0); h.add(1); h.add(2);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    h.add(kEast); h.add(kEast);
    h.add(12); h.add(13); // 4p 5p
    EXPECT_EQ(h.shanten(), 0);
    auto waits = h.waiting_tiles();
    EXPECT_FALSE(waits.empty());
    // Should wait on 3p(11) and 6p(14)
    bool has_3p = std::find(waits.begin(), waits.end(), 11) != waits.end();
    bool has_6p = std::find(waits.begin(), waits.end(), 14) != waits.end();
    EXPECT_TRUE(has_3p);
    EXPECT_TRUE(has_6p);
}

// 测试手牌的和牌分解。
TEST(HandTest, Decompose) {
    Hand h;
    // 123m 456m 789m 123p 11s
    h.add(0); h.add(1); h.add(2);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    h.add(9); h.add(10); h.add(11);
    h.add(18); h.add(18);
    auto decs = h.decompose();
    EXPECT_GE(decs.size(), 1u);
    // Should have 4 shuntsu + 1 jantai
    for (auto& dec : decs) {
        int shuntsu = 0, koutsu = 0, jantai = 0;
        for (auto& g : dec.groups) {
            if (g.type == WinGroup::Shuntsu) shuntsu += 1;
            if (g.type == WinGroup::Koutsu) koutsu += 1;
            if (g.type == WinGroup::Jantai) jantai += 1;
        }
        EXPECT_EQ(shuntsu + koutsu, 4);
        EXPECT_EQ(jantai, 1);
    }
}
