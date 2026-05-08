#pragma once
#include "tile.h"
#include "hand.h"
#include "meld.h"
#include "wall.h"
#include "player.h"
#include "action.h"
#include "yaku.h"
#include "score.h"
#include "rule_config.h"
#include <array>
#include <vector>
#include <random>
#include <functional>

// 整个对局流程的核心状态机：包含 4 家玩家、牌山、局数/场风、本场、立直棒等。
// 外部只需通过 `step` 施加动作，并读取 `legal_actions` 与局结果即可。
namespace mahjong {

// 一局流局原因类型（荒牌流局、四開槓、九種九牌等）。
enum class DrawReason {
    Exhaustive,   // 荒牌流局
    FourKans,     // 四開槓
    Kyushukyuhai, // 九種九牌流局
    FourWinds,    // 四風連打（可配置）
    FourRiichi,   // 四家立直流局（可配置）
    TripleRon     // 三家同時荣和流局（可配置）
};

// 引擎当前所处阶段，决定下一步可接受的动作集合。
enum class Phase {
    GAME_OVER,      // 整个半庄对局已结束
    ROUND_START,    // 新一局开始，尚未发牌/摸牌
    AFTER_DRAW,     // 某家自摸之后的选择阶段
    AFTER_CHI_PON,  // 吃/碰/明杠完成后，等待打出一张牌
    AFTER_DISCARD,  // 打牌后，其他玩家可以吃/碰/杠/荣
    AFTER_ANKAN,    // 暗杠完成后，处理岭上摸牌等
    AFTER_KAKAN,    // 加杠完成后，处理枪杠/岭上摸牌等
};

// 一局结束时（和牌或流局）的结果摘要。
struct RoundResult {
    bool is_draw = false;
    // 流局类型描述（荒牌流局、九种九牌、四风连打等），和牌时为空字符串。
    std::string draw_type;
    // 和牌玩家与放铳玩家（当前实现仅支持单人和牌，但预留多和扩展）。
    std::vector<int> winners;
    std::vector<int> losers;
    // 四家的点数变化量（正为加分，负为失分）。
    std::array<int, 4> score_changes{};
    // 庄家是否连庄。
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

    // 和牌方式与参与对家（自摸时 loser = -1）。
    bool is_tsumo = false;
    int winner = -1;
    int loser = -1;  // 自摸时为 -1
};

// 每次 `step` 返回的结果：是否结束一局/一场，并附上局结果。
struct StepResult {
    bool round_over = false;
    bool game_over = false;
    RoundResult round_result;
};

class Game {
public:
    Game();
    explicit Game(uint64_t seed);
    Game(uint64_t seed, const RuleConfig& cfg);
    explicit Game(const RuleConfig& cfg);

    void reset();

    // 为调试提供入口：使用完全自定义的 136 张牌山重置整局。
    // tiles: 长度必须为 kNumTiles（136），元素是 0..135 的一个排列。
    void reset_with_wall(const std::vector<int>& tiles);

    // 当前决策点：轮到哪家行动、处于哪个阶段、有哪些合法动作。
    int current_player() const { return current_player_; }
    Phase phase() const { return phase_; }
    const std::vector<Action>& legal_actions() const { return legal_actions_; }

    // 施加一个动作并推进状态机，返回本步结果（可能结束一局/整场）。
    StepResult step(const Action& action);

    // 当前整体状态查询（场风/局数/本场/立直棒/庄家/巡目等）。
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

    // 用于观测构建：最近一次打出的牌及其玩家。
    int last_discard() const { return last_discard_; }
    int last_discard_player() const { return last_discard_player_; }

    // 振听判定：某家是否因为自己舍牌而无法荣和当前牌。
    bool is_furiten(int player) const;

    // 调试/客户端使用：在当前状态和振听规则下，该玩家可以荣和哪些牌种类（0..33）。
    std::vector<int> ron_waiting_tiles(int player) const;

    // 测试探针：从首次 reset 开始，`start_round` 被调用过的总次数。
    // 用于回归 C-4（流局回到 generate_call_actions 又走第二次 start_round）。
    int round_start_count() const { return round_start_count_; }

    // 根据 RuleConfig 判定该 tile_id 是否为“红宝牌（赤ドラ）”。
    // 这里按 tile_index 的前 N 张副本视为红宝，从而支持 0..4 张红宝。
    bool is_red_dora(int tile_id) const;

private:
    std::mt19937 rng_;
    RuleConfig config_{};
    std::array<Player, 4> players_;
    Wall wall_;

    // 记录每家在一局内的第一次舍牌的牌种（用于“四风连打”判定）。
    // -1 表示该家还没有舍过牌。
    std::array<int, 4> first_discard_tile_type_{{-1, -1, -1, -1}};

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
    // 仅用于测试观测：从最近一次 reset 起 `start_round` 被调用的次数。
    int round_start_count_ = 0;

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
    StepResult end_round_draw(DrawReason reason);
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
