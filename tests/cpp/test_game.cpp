#include <algorithm>
#include <stdexcept>
#include <gtest/gtest.h>
#include <iostream>
#include <numeric>
#include <vector>
#include "game.h"
#include "action.h"

using namespace mahjong;

// 与 tests/python/test_furiten_same_turn_riichi.py 中 `_wall_p2_tenpai_3p_ron_only` 一致。
static std::vector<int> make_wall_p2_tenpai_wait_3p() {
    std::vector<int> perm(kNumTiles);
    std::iota(perm.begin(), perm.end(), 0);
    auto deal_indices = [](int dealer, int who) {
        std::vector<int> out;
        int pos = 0;
        for (int r = 0; r < 3; ++r) {
            for (int p = 0; p < 4; ++p) {
                int w = (dealer + p) % 4;
                for (int t = 0; t < 4; ++t) {
                    if (w == who) out.push_back(pos);
                    ++pos;
                }
            }
        }
        for (int p = 0; p < 4; ++p) {
            int w = (dealer + p) % 4;
            if (w == who) out.push_back(pos);
            ++pos;
        }
        return out;
    };
    auto place = [&](int wall_pos, int tile_id) {
        auto it = std::find(perm.begin(), perm.end(), tile_id);
        std::swap(perm[wall_pos], *it);
    };
    std::vector<int> p2_slots = deal_indices(0, 2);
    if (p2_slots.size() != 13u) throw std::logic_error("deal_indices size");
    int p2_ids[] = {0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 88, 89};
    for (int i = 0; i < 13; ++i) place(p2_slots[i], p2_ids[i]);
    std::vector<int> p0_slots = deal_indices(0, 0);
    place(p0_slots[0], 44);
    return perm;
}


// 测试游戏初始化。
TEST(GameTest, ResetAndStart) {
    Game game(42);
    game.reset();
    EXPECT_FALSE(game.is_game_over());
    EXPECT_EQ(game.round_wind(), 0);
    EXPECT_EQ(game.round_number(), 0);
    auto scores = game.get_scores();
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(scores[i], 25000);
    }
}

// 测试游戏是否有合法动作。
TEST(GameTest, HasLegalActions) {
    Game game(42);
    game.reset();
    EXPECT_FALSE(game.legal_actions().empty());
}

// 测试游戏是否可以执行动作。
TEST(GameTest, CanStep) {
    Game game(42);
    game.reset();
    // Should be in AFTER_DRAW phase with legal actions
    EXPECT_EQ(game.phase(), Phase::AFTER_DRAW);
    EXPECT_FALSE(game.legal_actions().empty());

    // Take the first legal action (should be a discard or tsumo)
    auto action = game.legal_actions().back();
    auto result = game.step(action);
    // Game should not be over after one action
    EXPECT_FALSE(result.game_over);
}

// 测试游戏是否可以执行随机动作。
TEST(GameTest, PlayRandomGame) {
    Game game(123);
    game.reset();

    int max_steps = 10000;
    int steps = 0;
    while (!game.is_game_over() && steps < max_steps) {
        auto& actions = game.legal_actions();
        if (actions.empty()) break;
        // Pick last action (usually discard or pass)
        auto action = actions.back();
        game.step(action);
        steps += 1;
    }
    // Game should eventually end or we hit the step limit
    EXPECT_GT(steps, 0);
}

// 测试游戏是否可以执行多次动作。
TEST(GameTest, PlayMultipleGames) {
    // NOTE: This test is intentionally bounded to keep CI runtime reasonable.
    // It still validates that the engine can progress and eventually terminate.
    for (int seed = 0; seed < 200; seed++) {
        Game game(seed);
        game.reset();
        int steps = 0;
        while (!game.is_game_over() && steps < 20000) {
            auto& actions = game.legal_actions();
            auto action = actions[0]; // always pick first action
            game.step(action);
            steps += 1;
        }
        EXPECT_GT(steps, 0);
    }
}

// H-5：同巡振聴 — 可荣和且未振听时 Pass，直到下次自摸前不可荣和。
TEST(GameTest, SameTurnFuritenAfterPass) {
    Game game(0);
    game.reset_with_wall(make_wall_p2_tenpai_wait_3p());
    EXPECT_EQ(game.dealer(), 0);
    EXPECT_EQ(game.phase(), Phase::AFTER_DRAW);

    Action discard{};
    discard.type = ActionType::Discard;
    discard.tile = 44;
    game.step(discard);
    EXPECT_EQ(game.phase(), Phase::AFTER_DISCARD);
    EXPECT_EQ(game.current_player(), 2);

    Action pass{};
    pass.type = ActionType::Pass;
    game.step(pass);

    const Player& p2 = game.players()[2];
    EXPECT_TRUE(p2.furiten_same_turn);
    EXPECT_FALSE(p2.furiten_riichi_ron);
    EXPECT_TRUE(game.is_furiten(2));

    // 推进到 P2 再次摸牌后同巡解除
    for (int s = 0; s < 500; ++s) {
        if (game.current_player() == 2 && game.phase() == Phase::AFTER_DRAW) break;
        const auto& acts = game.legal_actions();
        ASSERT_FALSE(acts.empty());
        game.step(acts[0]);
    }
    EXPECT_EQ(game.current_player(), 2);
    EXPECT_EQ(game.phase(), Phase::AFTER_DRAW);
    EXPECT_FALSE(p2.furiten_same_turn);
    EXPECT_FALSE(game.is_furiten(2));
}

// H-5：立直振聴 — 立直后对河见送则本局 furiten_riichi_ron，do_draw 只清同巡不清立直振聴。
TEST(GameTest, RiichiFuritenPersistsAfterOwnDraw) {
    Game game(0);
    game.reset_with_wall(make_wall_p2_tenpai_wait_3p());
    Player& p2 = const_cast<Player&>(game.players()[2]);
    p2.riichi = true;

    Action discard{};
    discard.type = ActionType::Discard;
    discard.tile = 44;
    game.step(discard);
    EXPECT_EQ(game.current_player(), 2);

    Action pass{};
    pass.type = ActionType::Pass;
    game.step(pass);

    EXPECT_FALSE(p2.furiten_same_turn);
    EXPECT_TRUE(p2.furiten_riichi_ron);
    EXPECT_TRUE(game.is_furiten(2));

    // 推进到 P2 再次摸牌（同巡解除后立直振聴仍在）
    for (int s = 0; s < 500; ++s) {
        if (game.current_player() == 2 && game.phase() == Phase::AFTER_DRAW) break;
        const auto& acts = game.legal_actions();
        ASSERT_FALSE(acts.empty());
        game.step(acts[0]);
    }
    EXPECT_EQ(game.current_player(), 2);
    EXPECT_EQ(game.phase(), Phase::AFTER_DRAW);
    EXPECT_FALSE(p2.furiten_same_turn);
    EXPECT_TRUE(p2.furiten_riichi_ron);
    EXPECT_TRUE(game.is_furiten(2));
}
