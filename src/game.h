#pragma once
#include "tile.h"
#include "hand.h"
#include "meld.h"
#include "wall.h"
#include "player.h"
#include "action.h"
#include "yaku.h"
#include "score.h"
#include <array>
#include <vector>
#include <random>
#include <functional>

namespace mahjong {

enum class Phase {
    GAME_OVER,
    ROUND_START,
    AFTER_DRAW,
    AFTER_CHI_PON,
    AFTER_DISCARD,
    AFTER_ANKAN,
    AFTER_KAKAN,
};

struct RoundResult {
    bool is_draw = false;
    std::string draw_type;
    std::vector<int> winners;
    std::vector<int> losers;
    std::array<int, 4> score_changes{};
    bool dealer_repeat = false;

    // Detailed scoring breakdown for the (single) winning hand.
    // 当前引擎仅支持单人和牌，这些字段描述本次和牌的点数计算过程。
    int han = 0;
    int fu = 0;
    int base_points = 0;
    int total_points = 0;
    bool is_yakuman = false;
    int yakuman_count = 0;
    std::string limit_name;
    std::vector<YakuResult> yakus;

    bool is_tsumo = false;
    int winner = -1;
    int loser = -1;  // 自摸时为 -1
};

struct StepResult {
    bool round_over = false;
    bool game_over = false;
    RoundResult round_result;
};

class Game {
public:
    Game();
    explicit Game(uint64_t seed);

    void reset();

    // 为调试提供入口：使用完全自定义的 136 张牌山重置整局。
    // tiles: 长度必须为 kNumTiles（136），元素是 0..135 的一个排列。
    void reset_with_wall(const std::vector<int>& tiles);

    // Current decision point
    int current_player() const { return current_player_; }
    Phase phase() const { return phase_; }
    const std::vector<Action>& legal_actions() const { return legal_actions_; }

    // Apply action and advance
    StepResult step(const Action& action);

    // State queries
    bool is_game_over() const { return phase_ == Phase::GAME_OVER; }
    const std::array<Player, 4>& players() const { return players_; }
    const Wall& wall() const { return wall_; }
    int round_wind() const { return round_wind_; }
    int round_number() const { return round_number_; }
    int honba() const { return honba_; }
    int riichi_sticks() const { return riichi_sticks_; }
    int dealer() const { return round_number_ % 4; }
    int turn_count() const { return turn_count_; }
    std::array<int, 4> get_scores() const;

    // For observation building
    int last_discard() const { return last_discard_; }
    int last_discard_player() const { return last_discard_player_; }

    // Furiten check
    bool is_furiten(int player) const;

    // For debugging / clients: tiles that can be won by Ron
    // (tile types 0-33) given current state and furiten rules.
    std::vector<int> ron_waiting_tiles(int player) const;

private:
    std::mt19937 rng_;
    std::array<Player, 4> players_;
    Wall wall_;

    int round_wind_ = 0;
    int round_number_ = 0;
    int honba_ = 0;
    int riichi_sticks_ = 0;

    Phase phase_ = Phase::ROUND_START;
    int current_player_ = 0;
    std::vector<Action> legal_actions_;

    int last_discard_ = -1;
    int last_discard_player_ = -1;
    int turn_count_ = 0;
    bool first_uninterrupted_turn_ = true;
    int consecutive_kan_count_ = 0;
    int total_kan_count_ = 0;

    // For call resolution after discard
    int call_check_player_ = -1;
    bool pending_riichi_ = false;

    // After-discard call checking
    std::array<Action, 4> pending_calls_{};
    int checking_call_for_ = -1;

    // Game progression
    void start_round();
    void deal_tiles();
    void do_draw(int player);
    void generate_draw_actions(int player);
    void generate_discard_after_call(int player);
    void generate_call_actions(int discarding_player, int discard_tile);

    // Action handlers
    StepResult handle_discard(const Action& action);
    StepResult handle_tsumo();
    StepResult handle_ron(int winner, int loser, int tile);
    StepResult handle_chi(const Action& action);
    StepResult handle_pon(const Action& action);
    StepResult handle_ankan(const Action& action);
    StepResult handle_minkan(const Action& action);
    StepResult handle_kakan(const Action& action);
    StepResult handle_riichi(const Action& action);
    StepResult handle_pass();
    StepResult handle_kyushukyuhai();

    // Round/game end
    StepResult end_round_win(int winner, int loser, bool is_tsumo, int win_tile);
    StepResult end_round_draw(const std::string& reason);
    void advance_round(bool dealer_repeat);
    bool check_game_end() const;

    // Utility
    bool can_tsumo(int player) const;
    bool can_ron(int player, int tile_type) const;
    bool can_riichi(int player) const;
    bool can_ankan(int player) const;
    bool can_kakan(int player) const;
    bool can_chi(int player, int discard_tile) const;
    bool can_pon(int player, int discard_tile) const;
    bool can_minkan(int player, int discard_tile) const;
    bool check_kyushukyuhai(int player) const;

    WinContext build_win_context(int player, int win_tile_type, WinType win_type) const;

    void next_decision_point();
    StepResult make_step_result(bool round_over = false, bool game_over = false);
};

} // namespace mahjong
