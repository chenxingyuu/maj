#include <gtest/gtest.h>
#include <iostream>
#include <algorithm>
#include "tile.h"
#include "hand.h"

using namespace mahjong;

// 调试用：打印听牌列表。
static void debug_print_waits(const char* label, const std::vector<int>& waits) {
    std::cout << "[" << label << "] waits(" << waits.size() << "):";
    for (int t : waits) {
        std::cout << " " << tile_type_to_string(t);
    }
    std::cout << std::endl;
}

// 调试用：打印手牌当前状态（张数 + 向听数）。
static void debug_print_hand_state(const char* label, const Hand& h) {
    std::cout << "[" << label << "] hand = " << h.to_string()
              << " total=" << h.total()
              << " shanten=" << h.shanten()
              << std::endl;
    if (h.shanten() == 0) {
        auto waits = h.waiting_tiles();
        debug_print_waits(label, waits);
    }
}

// 调试用：打印在给定副露数(open_melds)下的手牌状态与听牌。
static void debug_print_hand_state_with_open(const char* label,
                                             const Hand& h,
                                             int open_melds) {
    std::cout << "[" << label << "] hand(open_melds=" << open_melds << ") = "
              << h.to_string()
              << " total=" << h.total()
              << " shanten_with_open=" << h.shanten_with_open_melds(open_melds)
              << std::endl;
    if (h.shanten_with_open_melds(open_melds) == 0) {
        auto waits = h.waiting_tiles_with_open_melds(open_melds);
        debug_print_waits(label, waits);
    }
}

// 调试用：打印和牌分解列表。
static void debug_print_decompositions(const char* label,
                                       const std::vector<WinDecomposition>& decs) {
    std::cout << "[" << label << "] decompositions=" << decs.size() << std::endl;
    int idx = 0;
    for (const auto& dec : decs) {
        std::cout << "  dec#" << idx++ << ":";
        for (const auto& g : dec.groups) {
            const char* type_str =
                (g.type == WinGroup::Shuntsu ? "Shuntsu" :
                 g.type == WinGroup::Koutsu ? "Koutsu" : "Jantai");
            std::cout << " " << type_str << "(" << tile_type_to_string(g.tile_type) << ")";
        }
        std::cout << std::endl;
    }
}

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
    debug_print_hand_state("ShantenEmptyish", h);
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
    debug_print_hand_state("ShantenCompleteHand", h2);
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
    debug_print_hand_state("ShantenTenpai", h);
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
    debug_print_hand_state("ShantenAgari", h);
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
    debug_print_hand_state("ShantenChiitoitsu", h);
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
    debug_print_hand_state("ShantenKokushi", h);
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
    debug_print_hand_state("WaitingTiles", h);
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
    debug_print_hand_state("Decompose", h);
    debug_print_decompositions("Decompose", decs);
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

// ---------- 听牌形态更多用例 ----------

// 两面听：123m 456m 789m + 45p + 55s -> 听 3p/6p。
TEST(HandTest, TenpaiRyanmenExample) {
    Hand h;
    // 123m 456m 789m
    h.add(0); h.add(1); h.add(2);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    // 45p
    h.add(12); h.add(13);          // 4p,5p
    // 55s
    h.add(23); h.add(23);          // 6s,6s? (23=6s)
    debug_print_hand_state("TenpaiRyanmenExample", h);
    EXPECT_EQ(h.shanten(), 0);
    auto waits = h.waiting_tiles();
    // 3p(11) 和 6p(14) 必须都在等待列表中。
    EXPECT_NE(std::find(waits.begin(), waits.end(), 11), waits.end());
    EXPECT_NE(std::find(waits.begin(), waits.end(), 14), waits.end());
}

// 坎张听：123m 456m 789m + 24p + 55s -> 只有 3p 为和牌。
TEST(HandTest, TenpaiKanchanExample) {
    Hand h;
    h.add(0); h.add(1); h.add(2);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    // 24p
    h.add(10); h.add(12);          // 2p,4p
    // 55s
    h.add(23); h.add(23);          // 5s,5s
    debug_print_hand_state("TenpaiKanchanExample", h);
    EXPECT_EQ(h.shanten(), 0);
    auto waits = h.waiting_tiles();
    EXPECT_NE(std::find(waits.begin(), waits.end(), 11), waits.end()); // 3p
}

// 边张听：123m 456m 789m + 12p + 55s -> 只听 3p。
TEST(HandTest, TenpaiPenchanExample) {
    Hand h;
    h.add(0); h.add(1); h.add(2);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    // 12p
    h.add(9); h.add(10);           // 1p,2p
    // 55s
    h.add(23); h.add(23);
    debug_print_hand_state("TenpaiPenchanExample", h);
    EXPECT_EQ(h.shanten(), 0);
    auto waits = h.waiting_tiles();
    EXPECT_NE(std::find(waits.begin(), waits.end(), 11), waits.end()); // 3p
}

// 副露吃一组顺子后的两面听：场面有明吃 123m，闭手 456m 789m 45p 66s。
// 这里 Hand 仅表示闭手部分（456m 789m 45p 66s），open_melds=1。
TEST(HandTest, WaitingTilesWithOpenChiRyanmen) {
    Hand h;
    // 闭手：456m 789m 45p 55s
    h.add(3); h.add(4); h.add(5);      // 456m
    h.add(6); h.add(7); h.add(8);      // 789m
    h.add(12); h.add(13);              // 4p,5p
    h.add(23); h.add(23);              // 6s,6s

    int open_melds = 1;                // 已有一组明吃 123m
    debug_print_hand_state_with_open("WaitingTilesWithOpenChiRyanmen", h, open_melds);
    int s = h.shanten_with_open_melds(open_melds);
    // 明吃 123m 后，整体形状为 123m 456m 789m 66s + 45p，典型两面听，向听应为 0。
    EXPECT_EQ(s, 0);
    auto waits = h.waiting_tiles_with_open_melds(open_melds);
    // 应当两面听 3p(11) 和 6p(14)。
    bool has_3p_open = std::find(waits.begin(), waits.end(), 11) != waits.end();
    bool has_6p_open = std::find(waits.begin(), waits.end(), 14) != waits.end();
    EXPECT_TRUE(has_3p_open);
    EXPECT_TRUE(has_6p_open);
}

// 副露碰一组刻子后的听牌：场面有明碰 555p，闭手 123m 456m 789m 45p。
// Hand 仅表示闭手部分（33m 456m 789m 45p），open_melds=1。
TEST(HandTest, WaitingTilesWithOpenPon) {
    Hand h;
    // 闭手：33m 456m 789m 45p
    h.add(2); h.add(2);      // 33m
    h.add(3); h.add(4); h.add(5);      // 456m
    h.add(6); h.add(7); h.add(8);      // 789m
    h.add(12); h.add(13);              // 4p,5p

    int open_melds = 1;                // 已有一组明碰 555p
    debug_print_hand_state_with_open("WaitingTilesWithOpenPon", h, open_melds);
    int s = h.shanten_with_open_melds(open_melds);
    // 明碰 555p 后，整体形状 123m 456m 789m 555p + 45p，为四面子一塔子的听牌形，向听应为 0。
    EXPECT_EQ(s, 0);
    auto waits = h.waiting_tiles_with_open_melds(open_melds);
    // 闭手与无副露的两面听例相同，应当两面听 3p(11) 和 6p(14)。
    bool has_3p_open_pon = std::find(waits.begin(), waits.end(), 11) != waits.end();
    bool has_6p_open_pon = std::find(waits.begin(), waits.end(), 14) != waits.end();
    EXPECT_TRUE(has_3p_open_pon);
    EXPECT_TRUE(has_6p_open_pon);
}

// 国士无双十三面听：13 种幺九各 1 张，此时向听为 0，任意幺九都可以和牌。
TEST(HandTest, WaitingTilesKokushi13) {
    Hand h;
    for (int i = 0; i < kNumYaochuu; i += 1) {
        h.add(kYaochuuTypes[i]);
    }
    EXPECT_EQ(h.total(), kNumYaochuu);
    debug_print_hand_state("WaitingTilesKokushi13", h);
    EXPECT_EQ(h.shanten(), 0);

    auto waits = h.waiting_tiles();
    // 应该正好 13 种等待牌，全部为幺九牌。
    EXPECT_EQ(waits.size(), static_cast<size_t>(kNumYaochuu));
    for (int t : waits) {
        bool is_yaochuu_wait = false;
        for (int i = 0; i < kNumYaochuu; i += 1) {
            if (t == kYaochuuTypes[i]) {
                is_yaochuu_wait = true;
                break;
            }
        }
        EXPECT_TRUE(is_yaochuu_wait);
    }
}

// 国士无双单骑（只听一张）：12 种幺九 + 1 种幺九做对子，缺少的那一种为唯一听牌。
TEST(HandTest, WaitingTilesKokushiSingle) {
    Hand h;
    // 缺少 kYaochuuTypes[1]（例如 9m），其余 12 种各 1 张，再在 kYaochuuTypes[0] 上做对子。
    for (int i = 0; i < kNumYaochuu; i += 1) {
        if (i == 1) continue;              // 留作唯一听牌
        h.add(kYaochuuTypes[i]);
    }
    // 对子：1m
    h.add(kYaochuuTypes[0]);
    EXPECT_EQ(h.total(), 13);

    debug_print_hand_state("WaitingTilesKokushiSingle", h);
    // 国士形态下，向听应为 0（十三面待以外的单待）。
    EXPECT_EQ(h.shanten(), 0);

    auto waits = h.waiting_tiles();
    // 只应该听缺少的那一张幺九（kYaochuuTypes[1]）。
    EXPECT_EQ(waits.size(), 1u);
    EXPECT_EQ(waits[0], kYaochuuTypes[1]);
}

// ---------- C-1 / C-2 回归：开放手（含副露）的 is_agari / is_tenpai / waiting_tiles ----------

// 闭手 11 张恰好构成 3 面子 + 1 将牌，配合 1 副露视为完整和牌。
// 例：closed = 234m 456m 789m 11p（3+3+3+2=11）+ 1 副露(123p) → 4 面子 + 1 将牌。
TEST(HandTest, IsAgariWithOpenMeldsTrue) {
    Hand h;
    // 234m
    h.add(1); h.add(2); h.add(3);
    // 456m
    h.add(3); h.add(4); h.add(5);
    // 789m
    h.add(6); h.add(7); h.add(8);
    // 11p 将牌
    h.add(9); h.add(9);
    EXPECT_EQ(h.total(), 11);
    // 配合 1 组副露应当判定为和牌。
    EXPECT_TRUE(h.is_agari(/*open_melds=*/1));
    // 没有副露时 11 张当然不是和牌。
    EXPECT_FALSE(h.is_agari(/*open_melds=*/0));
}

// 闭手 8 张构成 2 面子 + 1 将牌，配合 2 副露视为完整和牌。
TEST(HandTest, IsAgariWithOpenMeldsTwoMelds) {
    Hand h;
    // 234m
    h.add(1); h.add(2); h.add(3);
    // 456m
    h.add(3); h.add(4); h.add(5);
    // 11p 将牌
    h.add(9); h.add(9);
    EXPECT_EQ(h.total(), 8);
    EXPECT_TRUE(h.is_agari(/*open_melds=*/2));
}

// 闭手 11 张但形状残缺，即使副露=1 也不应判定为和牌。
TEST(HandTest, IsAgariWithOpenMeldsFalseWhenIncomplete) {
    Hand h;
    // 234m 456m 789m + 1p 2p（缺将牌，仅是塔子）
    h.add(1); h.add(2); h.add(3);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    h.add(9); h.add(10);
    EXPECT_EQ(h.total(), 11);
    EXPECT_FALSE(h.is_agari(/*open_melds=*/1));
}

// 副露 1 组时，闭手 10 张听 1 张，is_tenpai(open_melds) 应返回 true。
TEST(HandTest, IsTenpaiWithOpenMeldsTrue) {
    Hand h;
    // 闭手：234m 456m 789m + 1p（缺将牌的单骑听）
    h.add(1); h.add(2); h.add(3);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    h.add(9);
    EXPECT_EQ(h.total(), 10);
    EXPECT_TRUE(h.is_tenpai(/*open_melds=*/1));
    // 默认无副露的 is_tenpai 不应该判 true（10 张闭手非合法听牌张数）。
    EXPECT_FALSE(h.is_tenpai());
}

// 副露 1 组时的等待牌：闭手 10 张听单 1p。
TEST(HandTest, WaitingTilesWithOpenMeldsTanki) {
    Hand h;
    h.add(1); h.add(2); h.add(3);
    h.add(3); h.add(4); h.add(5);
    h.add(6); h.add(7); h.add(8);
    h.add(9);  // 单 1p
    auto waits = h.waiting_tiles(/*open_melds=*/1);
    EXPECT_EQ(waits.size(), 1u);
    EXPECT_EQ(waits[0], 9);
}

// 七对子听一张：6 组对子 + 1 张单牌，单牌对应的种类为唯一听牌。
TEST(HandTest, WaitingTilesChiitoitsuSingle) {
    Hand h;
    // 对子：11m 22m 33m 44m 55p 66p
    h.add(0); h.add(0);   // 1m1m
    h.add(1); h.add(1);   // 2m2m
    h.add(2); h.add(2);   // 3m3m
    h.add(3); h.add(3);   // 4m4m
    h.add(13); h.add(13); // 5p5p
    h.add(14); h.add(14); // 6p6p
    // 单牌：7s
    h.add(24);            // 7s

    EXPECT_EQ(h.total(), 13);
    debug_print_hand_state("WaitingTilesChiitoitsuSingle", h);
    // 七对子形态下，shanten 应为 0（六对一单张）。
    EXPECT_EQ(h.shanten(), 0);

    auto waits = h.waiting_tiles();
    // 只应听 7s(24) 这一张。
    EXPECT_EQ(waits.size(), 1u);
    EXPECT_EQ(waits[0], 24);
}
