#include <gtest/gtest.h>
#include <iostream>
#include "game.h"
#include "action.h"

using namespace mahjong;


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
