#include "game.h"
#include <algorithm>
#include <cassert>
#include <set>

namespace mahjong {

static std::string draw_reason_to_string(DrawReason reason) {
    switch (reason) {
        case DrawReason::Exhaustive:
            return "荒牌流局";
        case DrawReason::FourKans:
            return "四開槓";
        case DrawReason::Kyushukyuhai:
            return "九種九牌流局";
        case DrawReason::FourWinds:
            return "四風連打";
        case DrawReason::FourRiichi:
            return "四家立直流局";
        case DrawReason::TripleRon:
            return "三家和了流局";
    }
    return "";
}

Game::Game() : rng_(std::random_device{}()), config_() {}
Game::Game(uint64_t seed) : rng_(seed), config_() {}

Game::Game(uint64_t seed, const RuleConfig& cfg) : rng_(seed), config_(cfg) {}
Game::Game(const RuleConfig& cfg) : rng_(std::random_device{}()), config_(cfg) {}

void Game::reset() {
    round_wind_ = 0;
    round_number_ = 0;
    honba_ = 0;
    riichi_sticks_ = 0;
    round_start_count_ = 0;
    for (int i = 0; i < 4; i++) {
        players_[i].score = config_.starting_points;
    }
    start_round();
}

void Game::reset_with_wall(const std::vector<int>& tiles) {
    // 初始化整场对局的状态，与 reset 保持一致
    round_wind_ = 0;
    round_number_ = 0;
    honba_ = 0;
    riichi_sticks_ = 0;
    round_start_count_ = 1;  // reset_with_wall 自身相当于一次 round-start 注入。
    for (int i = 0; i < 4; i++) {
        players_[i].score = config_.starting_points;
    }

    // 使用自定义牌山替代随机洗牌
    wall_ = Wall();
    wall_.set_tiles(tiles);

    for (int i = 0; i < 4; i++) {
        players_[i].reset_for_round();
        players_[i].seat_wind = (i - dealer() + 4) % 4;
    }

    turn_count_ = 0;
    first_uninterrupted_turn_ = true;
    consecutive_kan_count_ = 0;
    total_kan_count_ = 0;
    last_discard_ = -1;
    last_discard_player_ = -1;
    pending_riichi_ = false;
    first_discard_tile_type_.fill(-1);

    deal_tiles();
    do_draw(dealer());
}

std::array<int, 4> Game::get_scores() const {
    return {players_[0].score, players_[1].score, players_[2].score, players_[3].score};
}

bool Game::is_red_dora(int tile_id) const {
    int t = tile_type(tile_id);
    int idx = tile_index(tile_id);
    if (idx < 0) return false;
    // 5m / 5p / 5s tile_type are 4 / 13 / 22 in this engine's tile_type scheme.
    if (t == 4) return idx < config_.num_red_man;
    if (t == 13) return idx < config_.num_red_pin;
    if (t == 22) return idx < config_.num_red_sou;
    return false;
}

// -------- 一局（Round）的生命周期 --------
// 开始一局。
void Game::start_round() {
    round_start_count_ += 1;
    // 重置牌山。
    wall_ = Wall();
    // 洗牌。
    wall_.shuffle(rng_);

    // 重置玩家。
    for (int i = 0; i < 4; i++) {
        // 重置玩家。
        players_[i].reset_for_round();
        // 设置玩家座位风。
        players_[i].seat_wind = (i - dealer() + 4) % 4;
    }

    // 重置巡目。
    turn_count_ = 0;
    // 重置第一局无中断。
    first_uninterrupted_turn_ = true;
    // 重置连杠次数。
    consecutive_kan_count_ = 0;
    // 重置总杠次数。
    total_kan_count_ = 0;
    // 重置最近一次打牌。
    last_discard_ = -1;
    // 重置最近一次打牌玩家。
    last_discard_player_ = -1;
    // 重置立直等待。
    pending_riichi_ = false;
    first_discard_tile_type_.fill(-1);

    // 发牌。
    deal_tiles();
    do_draw(dealer());
}

// 发牌。
void Game::deal_tiles() {
    // 发三圈牌。
    for (int round = 0; round < 3; round++) {
        // 遍历所有玩家。
        for (int p = 0; p < 4; p++) {
            int who = (dealer() + p) % 4;
            // 发四张牌。
            for (int t = 0; t < 4; t++) {
                // 摸牌。
                int tid = wall_.draw();
                // 添加牌到玩家手牌。
                players_[who].add_tile(tid);
            }
        }
    }
    // 发最后一张牌。
    for (int p = 0; p < 4; p++) {
        int who = (dealer() + p) % 4;
        // 摸最后一张牌。
        int tid = wall_.draw();
        // 添加牌到玩家手牌。
        players_[who].add_tile(tid);
    }
}

// 摸牌。
void Game::do_draw(int player) {
    int tid = wall_.draw();
    // 若牌山为空，则按荒牌流局收尾。
    // `end_round_draw` 自身负责设置 phase（GAME_OVER 或开启新一局后 AFTER_DRAW），
    // 这里不要再覆盖（C-3）。
    if (tid < 0) {
        end_round_draw(DrawReason::Exhaustive);
        return;
    }
    // 添加牌到玩家手牌。
    players_[player].add_tile(tid);
    // 同巡振聴在「自家下一次自摸」后解除（本引擎里即本次 wall::draw 完成时）。
    players_[player].furiten_same_turn = false;
    // 设置当前玩家。
    current_player_ = player;
    turn_count_ += 1;
    // 生成摸牌动作。
    generate_draw_actions(player);
    // 设置阶段。
    phase_ = Phase::AFTER_DRAW;
}

// -------- 合法动作生成（摸牌后/打牌后）--------

// 生成摸牌动作。
void Game::generate_draw_actions(int player) {
    // 清空合法动作。
    legal_actions_.clear();
    // 获取玩家。
    auto& p = players_[player];
    // 若可以自摸，则添加自摸动作。
    if (can_tsumo(player)) {
        Action a;
        a.type = ActionType::Tsumo;
        legal_actions_.push_back(a);
    }

    // 若可以九种九牌，则添加九种九牌动作。
    if (check_kyushukyuhai(player)) {
        Action a;
        a.type = ActionType::Kyushukyuhai;
        legal_actions_.push_back(a);
    }

    // 若可以暗杠，则添加暗杠动作。
    if (can_ankan(player)) {
        // 遍历所有牌种。
        for (int t = 0; t < kNumTileTypes; t++) {
            // 若手牌中该牌种有 4 张，则添加暗杠动作。
            if (p.hand.count(t) == 4) {
                // 添加暗杠动作。
                Action a;
                a.type = ActionType::Ankan;
                a.target = t;
                // 查找该牌种的 4 张牌。
                for (auto tid : p.hand_tiles) {
                    // 若该牌种的牌 ID 与该牌种相同，则设置牌 ID。
                    if (tile_type(tid) == t) {
                        if (a.tile == -1) a.tile = tid;
                    }
                }
                // 添加暗杠动作。
                legal_actions_.push_back(a);
            }
        }
    }

    // 若可以加杠，则添加加杠动作。
    if (can_kakan(player)) {
        // 遍历所有副露。
        for (auto& m : p.melds) {
            // 若副露类型不为碰，则跳过。
            if (m.type != MeldType::Pon) continue;
            int mt = m.first_tile_type();
            // 若手牌中该牌种有 1 张，则添加加杠动作。
            if (p.hand.count(mt) >= 1) {
                // 添加加杠动作。
                Action a;
                a.type = ActionType::Kakan;
                a.target = mt;
                // 遍历手牌。
                for (auto tid : p.hand_tiles) {
                    // 若该牌种的牌 ID 与该牌种相同，则设置牌 ID。
                    if (tile_type(tid) == mt) { a.tile = tid; break; }
                }
                // 添加加杠动作。
                legal_actions_.push_back(a);
            }
        }
    }

    // Riichi + Discard
    if (can_riichi(player)) {
        // 创建立直牌种集合。
        std::set<int> riichi_types;
        // 遍历手牌。
        for (auto tid : p.hand_tiles) {
            // 获取牌种。   
            int tt = tile_type(tid);
            // 若该牌种已在立直牌种集合中，则跳过。
            if (riichi_types.count(tt)) continue;
            // 创建临时手牌。
            Hand temp = p.hand;
            // 移除该牌种。
            temp.remove(tt);
            // 若临时手牌的向听数为 0，则添加立直动作。
            if (temp.shanten() == 0) {
                riichi_types.insert(tt);
                // 添加立直动作。
                Action a;
                a.type = ActionType::Riichi;
                a.tile = tid;
                legal_actions_.push_back(a);
            }
        }
    }

    // Discard
    if (p.riichi) {
        // 若立直，则添加摸切动作。
        Action a;
        a.type = ActionType::Discard;
        a.tile = p.drawn_tile();
        legal_actions_.push_back(a);
    } else {
        // 若不立直，则添加摸切动作。
        std::set<int> discard_types;
        // 遍历手牌。
        for (auto tid : p.hand_tiles) {
            // 获取牌种。
            int tt = tile_type(tid);
            // 若该牌种已在摸切牌种集合中，则跳过。
            if (discard_types.count(tt)) continue;
            // 添加摸切牌种。
            discard_types.insert(tt);
            // 添加摸切动作。
            Action a;
            a.type = ActionType::Discard;
            a.tile = tid;
            legal_actions_.push_back(a);
        }
    }
}

// 生成摸切动作。
void Game::generate_discard_after_call(int player) {
    // 清空合法动作。
    legal_actions_.clear();
    // 获取玩家。
    auto& p = players_[player];
    // 创建立直牌种集合。
    std::set<int> discard_types;
    // 遍历手牌。
    for (auto tid : p.hand_tiles) {
        // 获取牌种。
        int tt = tile_type(tid);
        // 若该牌种已在摸切牌种集合中，则跳过。
        if (discard_types.count(tt)) continue;
        // 添加摸切牌种。
        discard_types.insert(tt);
        // 添加摸切动作。
        Action a;
        a.type = ActionType::Discard;
        a.tile = tid;
        legal_actions_.push_back(a);
    }
}

// 生成吃碰杠动作。
void Game::generate_call_actions(int discarding_player, int discard_tile) {
    // 清空合法动作。
    legal_actions_.clear();
    // 获取牌种。
    int dt = tile_type(discard_tile);
    // 遍历所有玩家。
    for (int offset = 1; offset <= 3; offset++) {
        int p = (discarding_player + offset) % 4;

        // 若可以荣和，则添加荣和动作。
        if (can_ron(p, dt) && !is_furiten(p)) {
            // 添加荣和动作。
            Action a;
            a.type = ActionType::Ron;
            a.tile = discard_tile;
            legal_actions_.push_back(a);
        }
    }

    // 若可以碰，则添加碰动作。
    for (int offset = 1; offset <= 3; offset++) {
        int p = (discarding_player + offset) % 4;
        if (can_pon(p, discard_tile)) {
            // 添加碰动作。
            Action a;
            a.type = ActionType::Pon;
            a.tile = discard_tile;
            a.target = p;
            legal_actions_.push_back(a);
        }
    }

    // 若可以明杠，则添加明杠动作。
    for (int offset = 1; offset <= 3; offset++) {
        int p = (discarding_player + offset) % 4;
        if (can_minkan(p, discard_tile)) {
            // 添加明杠动作。
            Action a;
            a.type = ActionType::Minkan;
            a.tile = discard_tile;
            a.target = p;   
            legal_actions_.push_back(a);
        }
    }   
    // 若可以吃，则添加吃动作。
    int shimocha = (discarding_player + 1) % 4;
    if (can_chi(shimocha, discard_tile)) {
        // 获取牌种。
        int dt_type = tile_type(discard_tile);
        // 获取牌种数量。
        int num = number_of(dt_type);
        // 获取牌种基数。
        int suit_base = (dt_type / 9) * 9;
        // 若牌种数量大于等于 2，且手牌中该牌种有 2 张，则添加吃动作。
        if (num >= 2 && players_[shimocha].hand.count(dt_type - 2) > 0 &&
            players_[shimocha].hand.count(dt_type - 1) > 0) {
            // 添加吃动作。
            Action a;
            a.type = ActionType::Chi;
            a.tile = discard_tile;
            a.target = dt_type - 2;  // 第一个牌种。
            legal_actions_.push_back(a);
        }
        // 若牌种数量大于等于 1，且手牌中该牌种有 1 张，则添加吃动作。
        if (num >= 1 && num <= 7 &&
            players_[shimocha].hand.count(dt_type - 1) > 0 &&
            players_[shimocha].hand.count(dt_type + 1) > 0) {
            // 添加吃动作。
            Action a;
            a.type = ActionType::Chi;
            a.tile = discard_tile;
            a.target = dt_type - 1;
            legal_actions_.push_back(a);
        }
        // 若牌种数量小于等于 6，且手牌中该牌种有 1 张，则添加吃动作。
        if (num <= 6 && players_[shimocha].hand.count(dt_type + 1) > 0 &&
            players_[shimocha].hand.count(dt_type + 2) > 0) {
            // 添加吃动作。
            Action a;
            a.type = ActionType::Chi;
            a.tile = discard_tile;
            a.target = dt_type;
            legal_actions_.push_back(a);
        }
    }

    // 若可以过，则添加过动作。
    Action pass;
    pass.type = ActionType::Pass;
    legal_actions_.push_back(pass);

    // 若合法动作不为空，则找到最高优先级玩家。
    if (!legal_actions_.empty()) {
        // 优先级：荣和 > 碰/杠 > 吃 > 过
        // 遍历所有合法动作。
        for (auto& a : legal_actions_) {
            // 若动作类型为荣和，则找到荣和玩家。
            if (a.type == ActionType::Ron) {
                // 遍历所有玩家。
                for (int offset = 1; offset <= 3; offset++) {
                    // 获取玩家。
                    int p = (discarding_player + offset) % 4;
                    // 若可以荣和，且不是振听，则设置当前玩家。
                    if (can_ron(p, dt) && !is_furiten(p)) {
                        current_player_ = p;
                        // 返回。
                        return;
                    }
                }
            }
        }

        // 过滤掉当前玩家的动作。
        // 遍历所有合法动作。
        for (auto& a : legal_actions_) {
            // 若动作类型为碰或杠，则设置当前玩家。
            if (a.type == ActionType::Pon || a.type == ActionType::Minkan) {
                current_player_ = a.target;
                // 返回。
                break;
            }
            // 若动作类型为吃，则设置当前玩家。
            if (a.type == ActionType::Chi) {
                current_player_ = shimocha;
                // 返回。
                break;
            }
        }
    }

    // 过滤掉当前玩家的动作。
    std::vector<Action> filtered;
    for (auto& a : legal_actions_) {
        if (a.type == ActionType::Pass) {
            // 添加过动作。
            filtered.push_back(a);
        } else if (a.type == ActionType::Ron && can_ron(current_player_, dt) && !is_furiten(current_player_)) {
            // 添加荣和动作。
            filtered.push_back(a);
        } else if ((a.type == ActionType::Pon || a.type == ActionType::Minkan) && a.target == current_player_) {
            // 添加碰或杠动作。
            filtered.push_back(a);
        } else if (a.type == ActionType::Chi && current_player_ == shimocha) {
            // 添加吃动作。
            filtered.push_back(a);
        }
    }
    // 设置合法动作。
    legal_actions_ = filtered;

    // 若合法动作只有一个 Pass，则跳过吃碰杠阶段，直接推进。
    if (legal_actions_.size() == 1 && legal_actions_[0].type == ActionType::Pass) {
        int next = (discarding_player + 1) % 4;
        if (wall_.is_empty()) {
            // 荒牌流局。`end_round_draw` 内部会负责开启新一局 / 设置 GAME_OVER，
            // 这里不要再额外 start_round（C-4），否则同一次"局结束"会触发两次 start_round。
            end_round_draw(DrawReason::Exhaustive);
            return;
        }
        do_draw(next);
    }
}

// -------- Step --------
// 施加一个动作并推进状态机，返回本步结果（可能结束一局/整场）。
StepResult Game::step(const Action& action) {
    StepResult sr;
    // 根据动作类型处理。
    switch (action.type) {
        case ActionType::Discard:
            // 处理摸切动作。
            sr = handle_discard(action);
            break;
        case ActionType::Tsumo:
            // 处理自摸动作。
            sr = handle_tsumo();
            break;
        case ActionType::Ron:
            // 处理荣和动作。
            sr = handle_ron(current_player_, last_discard_player_, last_discard_);
            break;
        case ActionType::Chi:
            // 处理吃动作。
            sr = handle_chi(action);
            break;
        case ActionType::Pon:
            // 处理碰动作。
            sr = handle_pon(action);
            break;
        case ActionType::Ankan:
            // 处理暗杠动作。
            sr = handle_ankan(action);
            break;
        case ActionType::Minkan:
            // 处理明杠动作。
            sr = handle_minkan(action);
            break;
        case ActionType::Kakan:
            // 处理加杠动作。
            sr = handle_kakan(action);
            break;
        case ActionType::Riichi:
            // 处理立直动作。
            sr = handle_riichi(action);
            break;
        case ActionType::Pass:
            // 处理过动作。
            sr = handle_pass();
            break;
        case ActionType::Kyushukyuhai:
            sr = handle_kyushukyuhai();
            break;
        default:
            break;
    }
    // 返回本步结果。
    return sr;
}

// -------- Action handlers --------
// 处理摸切动作。
StepResult Game::handle_discard(const Action& action) {
    auto& p = players_[current_player_];
    // 获取牌种。
    int tid = action.tile;
    int dt = tile_type(tid);
    bool is_tsumogiri = (tid == p.drawn_tile());
    // 移除手牌。
    p.remove_tile(tid);
    // 添加舍牌。
    p.discards.push_back(tid);
    // 添加自摸标记。
    p.tsumogiri.push_back(is_tsumogiri);
    // 添加立直标记。
    p.after_riichi.push_back(p.riichi);
    // 设置摸入牌为 -1。
    p.set_drawn_tile(-1);

    // 设置最近一次舍牌。
    last_discard_ = tid;
    // 设置最近一次舍牌玩家。
    last_discard_player_ = current_player_;

    // 记录本局每家第一次舍牌的牌种（用于“四风连打”）。
    if (first_discard_tile_type_[current_player_] == -1) {
        first_discard_tile_type_[current_player_] = dt;
    }

    // 若存在立直标记，则设置立直标记。
    if (pending_riichi_) {
        // 设置立直标记。
        p.riichi = true;
        // 若巡目小于等于 4，且第一轮未中断，则设置双立直标记。
        if (turn_count_ <= 4 && first_uninterrupted_turn_) {
            // 设置双立直标记。
            p.double_riichi = true;
        }
        // 设置一发标记。
        p.ippatsu = true;
        // 设置立直舍牌索引。
        p.riichi_discard_index = static_cast<int>(p.discards.size()) - 1;
        // 扣除立直棒。
        p.score -= config_.riichi_deposit;
        // 增加立直棒数。
        riichi_sticks_ += 1;
        // 清除立直标记。
        pending_riichi_ = false;

        // 四家立直流局：当完成第 4 家立直声明且满足“首轮无中断”条件时立即判定。
        if (config_.enable_four_riichi_draw &&
            first_uninterrupted_turn_ &&
            turn_count_ <= 4) {
            int riichi_cnt = 0;
            for (int i = 0; i < 4; i++) {
                if (players_[i].riichi) riichi_cnt += 1;
            }
            if (riichi_cnt == 4) {
                return end_round_draw(DrawReason::FourRiichi);
            }
        }
    }

    // 清除当前玩家的一发标记。
    // 当吃碰杠发生或当前玩家下次摸牌后，一发标记被清除。
    for (int i = 0; i < 4; i++) {
        // 若玩家不是当前玩家，且存在一发标记，则清除一发标记。
        if (i != current_player_ && players_[i].ippatsu) {
            // 清除一发标记。
            players_[i].ippatsu = false;
        }
    }
    // 设置第一轮未中断标记。
    first_uninterrupted_turn_ = first_uninterrupted_turn_ && (turn_count_ <= 4);

    // 四風連打：四家第一次舍牌都为风牌且三家与一家的“风牌种类”一致。
    if (config_.enable_four_wind_draw && first_uninterrupted_turn_) {
        bool all_discarded = true;
        int wind_tt = first_discard_tile_type_[0];
        if (wind_tt == -1) all_discarded = false;
        if (all_discarded && !is_wind(wind_tt)) all_discarded = false;
        for (int i = 1; i < 4 && all_discarded; i++) {
            if (first_discard_tile_type_[i] == -1) { all_discarded = false; break; }
            if (!is_wind(first_discard_tile_type_[i])) { all_discarded = false; break; }
            if (first_discard_tile_type_[i] != wind_tt) { all_discarded = false; break; }
        }
        if (all_discarded) {
            return end_round_draw(DrawReason::FourWinds);
        }
    }

    // 三家和了流局：同一张舍牌下，若至少三家同时可荣和则直接判定。
    if (config_.enable_triple_ron_draw) {
        int ron_cnt = 0;
        for (int offset = 1; offset <= 3; offset++) {
            int rp = (current_player_ + offset) % 4;
            if (can_ron(rp, dt) && !is_furiten(rp)) {
                ron_cnt += 1;
            }
        }
        if (ron_cnt >= 3) {
            return end_round_draw(DrawReason::TripleRon);
        }
    }

    // 生成吃碰杠动作。
    phase_ = Phase::AFTER_DISCARD;
    generate_call_actions(current_player_, tid);
    // 返回本步结果。
    return make_step_result();
}

// 处理自摸动作。
StepResult Game::handle_tsumo() {
    // 获取当前玩家。
    int player = current_player_;
    // 获取摸入牌。
    int win_tile = players_[player].drawn_tile();
    // 和牌。
    return end_round_win(player, -1, true, win_tile);
}
// 处理荣和动作。   
StepResult Game::handle_ron(int winner, int loser, int tile) {
    return end_round_win(winner, loser, false, tile);
}
// 处理吃动作。
StepResult Game::handle_chi(const Action& action) {
    // 获取吃动作的目标玩家。
    int player = (last_discard_player_ + 1) % 4;  // shimocha
    // 获取吃动作的目标玩家。
    auto& p = players_[player];
    // 获取吃动作的目标牌种。
    int dt = tile_type(action.tile);
    // 获取吃动作的目标牌种。
    int seq_start = action.target;

    // 清除所有玩家的一发标记。
    for (int i = 0; i < 4; i++) players_[i].ippatsu = false;
    first_uninterrupted_turn_ = false;

    // 移除吃动作的目标牌从手牌中移除。
    // 构建吃动作的面子。
    Meld m;
    m.type = MeldType::Chi;
    m.called_tile = static_cast<uint8_t>(action.tile);
    m.from_who = 3; // kamicha (left player)
    m.tile_count = 3;
    m.tiles[0] = static_cast<uint8_t>(action.tile);

    int idx = 1;
    // 遍历吃动作的目标牌种。
    for (int tt = seq_start; tt < seq_start + 3; tt++) {
        if (tt == dt) continue;
        // 遍历手牌。
        for (auto it = p.hand_tiles.begin(); it != p.hand_tiles.end(); ++it) {
            // 若牌种相同，则跳过。
            if (tile_type(*it) == tt) {
                m.tiles[idx] = static_cast<uint8_t>(*it);
                idx += 1;
                p.remove_tile(*it);
                break;
            }
        }
    }
    // 添加面子。
    p.melds.push_back(m);
    // 设置当前玩家。
    current_player_ = player;
    // 设置阶段为吃碰杠阶段。
    phase_ = Phase::AFTER_CHI_PON;
    // 生成吃碰杠动作。
    generate_discard_after_call(player);
    // 返回本步结果。

    return make_step_result();
}

// 处理碰动作。
StepResult Game::handle_pon(const Action& action) {
    // 获取碰动作的目标玩家。
    int player = action.target;
    // 获取碰动作的目标玩家。
    auto& p = players_[player];
    // 获取碰动作的目标牌种。
    int dt = tile_type(action.tile);

    // 清除所有玩家的一发标记。
    for (int i = 0; i < 4; i++) players_[i].ippatsu = false;
    // 设置第一轮未中断标记。
    first_uninterrupted_turn_ = false;

    // 构建碰动作的面子。
    Meld m;
    m.type = MeldType::Pon;
    m.called_tile = static_cast<uint8_t>(action.tile);
    // 设置碰动作的来源玩家。
    m.from_who = static_cast<uint8_t>((last_discard_player_ - player + 4) % 4);
    // 设置碰动作的面子牌数。
    m.tile_count = 3;
    // 设置碰动作的面子牌。
    m.tiles[0] = static_cast<uint8_t>(action.tile);

    int idx = 1;
    // 遍历碰动作的目标牌种。
    int count = 0;
    for (auto it = p.hand_tiles.begin(); it != p.hand_tiles.end() && count < 2;) {
        // 若牌种相同，则跳过。
        if (tile_type(*it) == dt) {
            // 添加碰动作的面子牌。
            m.tiles[idx] = static_cast<uint8_t>(*it);
            idx += 1;
            count += 1;
            // 移除碰动作的目标牌。
            p.hand.remove(dt);
            it = p.hand_tiles.erase(it);
        } else {
            ++it;
        }
    }
    // 添加碰动作的面子。
    p.melds.push_back(m);
    // 设置当前玩家。
    current_player_ = player;
    // 设置阶段为吃碰杠阶段。
    phase_ = Phase::AFTER_CHI_PON;
    // 生成吃碰杠动作。
    generate_discard_after_call(player);
    // 返回本步结果。
    return make_step_result();
}

// 处理暗杠动作。
StepResult Game::handle_ankan(const Action& action) {
    // 获取暗杠动作的目标玩家。
    auto& p = players_[current_player_];
    // 获取暗杠动作的目标牌种。
    int tt = action.target;
    // 构建暗杠动作的面子。

    Meld m;
    // 设置暗杠动作的面子类型。
    m.type = MeldType::Ankan;
    // 设置暗杠动作的来源玩家。
    m.from_who = 0;
    // 设置暗杠动作的面子牌数。
    m.tile_count = 4;

    int idx = 0;
    // 遍历暗杠动作的目标牌种。
    for (auto it = p.hand_tiles.begin(); it != p.hand_tiles.end();) {
        // 若牌种相同，则跳过。
        if (tile_type(*it) == tt && idx < 4) {
            // 添加暗杠动作的面子牌。
            m.tiles[idx] = static_cast<uint8_t>(*it);
            idx += 1;
            // 移除暗杠动作的目标牌。
            p.hand.remove(tt);
            // 移除暗杠动作的目标牌。
            it = p.hand_tiles.erase(it);
        } else {
            ++it;
        }
    }
    // 设置暗杠动作的被杠牌。
    m.called_tile = m.tiles[0];
    // 添加暗杠动作的面子。
    p.melds.push_back(m);
    // 增加暗杠次数。
    total_kan_count_ += 1;
    // 检查四開槓。
    {
        // 统计总杠数。
        int total_kans = 0;
        // 统计有杠的玩家数。
        int players_with_kans = 0;
        // 统计最后一个有杠的玩家。
        int last_player_with_kans = -1;
        // 遍历所有玩家。
        for (int i = 0; i < 4; ++i) {
            // 统计该玩家的面子数。
            int kc = 0;
            // 遍历该玩家的面子。
            for (auto& m2 : players_[i].melds) {
                if (m2.is_kan()) kc += 1;
            }
            // 若该玩家有杠，则增加有杠的玩家数。
            if (kc > 0) {
                players_with_kans += 1;
                // 设置最后一个有杠的玩家。
                last_player_with_kans = i;
            }
            // 增加总杠数。
            total_kans += kc;
        }
        // 若总杠数大于等于 4，则检查四開槓。
        if (total_kans >= 4) {
            // 若只有一个玩家有杠，则检查该玩家是否有四个以上的杠。
            bool single_player_all_four = (players_with_kans == 1);
            if (single_player_all_four) {
                // 统计该玩家的面子数。
                int kc = 0;
                for (auto& m2 : players_[last_player_with_kans].melds) {
                    if (m2.is_kan()) kc += 1;
                }
                // 若该玩家有四个以上的杠，则设置为 true。
                single_player_all_four = (kc >= 4);
            }
            // 若该玩家没有四个以上的杠，则流局。
            if (!single_player_all_four) {
                // 流局。
                return end_round_draw(DrawReason::FourKans);
            }
        }
    }
    // 揭示新的宝牌指示牌。
    wall_.reveal_new_dora();

    // 从岭上摸牌。
    int rinshan_tile = wall_.draw_rinshan();
    // 若岭上没有牌，则流局。
    if (rinshan_tile < 0) {
        // 流局。
        return end_round_draw(DrawReason::Exhaustive);
    }
    // 添加摸到的牌。
    p.add_tile(rinshan_tile);
    // 设置阶段为摸牌阶段。
    phase_ = Phase::AFTER_DRAW;
    // 生成摸牌动作。
    generate_draw_actions(current_player_);
    // 返回本步结果。
    return make_step_result();
}

// 处理明杠动作。
StepResult Game::handle_minkan(const Action& action) {
    // 获取明杠动作的目标玩家。
    int player = action.target;
    // 获取明杠动作的目标玩家。
    auto& p = players_[player];
    // 获取明杠动作的目标牌种。
    int dt = tile_type(action.tile);

    // 清除所有玩家的一发标记。
    for (int i = 0; i < 4; i++) players_[i].ippatsu = false;
    // 设置第一轮未中断标记。
    first_uninterrupted_turn_ = false;

    // 构建明杠动作的面子。
    Meld m;
    // 设置明杠动作的面子类型。
    m.type = MeldType::Minkan;
    // 设置明杠动作的来源玩家。
    m.called_tile = static_cast<uint8_t>(action.tile);
    // 设置明杠动作的来源玩家。
    m.from_who = static_cast<uint8_t>((last_discard_player_ - player + 4) % 4);
    // 设置明杠动作的面子牌数。
    m.tile_count = 4;
    // 设置明杠动作的面子牌。
    m.tiles[0] = static_cast<uint8_t>(action.tile);

    int idx = 1;
    // 遍历明杠动作的目标牌种。
    int count = 0;
    for (auto it = p.hand_tiles.begin(); it != p.hand_tiles.end() && count < 3;) {
        // 若牌种相同，则跳过。
        if (tile_type(*it) == dt) {
            m.tiles[idx] = static_cast<uint8_t>(*it);
            idx += 1;
            count += 1;
            // 移除明杠动作的目标牌。
            p.hand.remove(dt);
            // 移除明杠动作的目标牌。
            it = p.hand_tiles.erase(it);
        } else {
            ++it;
        }
    }
    // 添加明杠动作的面子。
    p.melds.push_back(m);

    total_kan_count_ += 1;
    // 检查四開槓。
    {
        // 统计总杠数。
        int total_kans = 0;
        // 统计有杠的玩家数。
        int players_with_kans = 0;
        // 统计最后一个有杠的玩家。
        int last_player_with_kans = -1;
        // 遍历所有玩家。
        for (int i = 0; i < 4; ++i) {
            // 统计该玩家的面子数。
            int kc = 0;
            // 遍历该玩家的面子。
            for (auto& m2 : players_[i].melds) {
                if (m2.is_kan()) kc += 1;
            }
            // 若该玩家有杠，则增加有杠的玩家数。
            if (kc > 0) {
                players_with_kans += 1;
                // 设置最后一个有杠的玩家。
                last_player_with_kans = i;
            }
            // 增加总杠数。
            total_kans += kc;
        }
        // 若总杠数大于等于 4，则检查四開槓。
        if (total_kans >= 4) {
            // 若只有一个玩家有杠，则检查该玩家是否有四个以上的杠。
            bool single_player_all_four = (players_with_kans == 1);
            if (single_player_all_four) {
                // 统计该玩家的面子数。
                int kc = 0;
                for (auto& m2 : players_[last_player_with_kans].melds) {
                    if (m2.is_kan()) kc += 1;
                }
                single_player_all_four = (kc >= 4);
            }
            // 若该玩家没有四个以上的杠，则流局。
            if (!single_player_all_four) {
                // 流局。
                return end_round_draw(DrawReason::FourKans);
            }
        }
    }
    // 揭示新的宝牌指示牌。
    wall_.reveal_new_dora();
    // 从岭上摸牌。
    int rinshan_tile = wall_.draw_rinshan();
    // 若岭上没有牌，则流局。
    if (rinshan_tile < 0) {
        // 流局。
        return end_round_draw(DrawReason::Exhaustive);
    }
    // 添加摸到的牌。
    p.add_tile(rinshan_tile);
    // 设置阶段为摸牌阶段。
    phase_ = Phase::AFTER_DRAW;
    // 生成摸牌动作。
    generate_draw_actions(player);
    // 返回本步结果。
    return make_step_result();
}

// 处理加杠动作。
StepResult Game::handle_kakan(const Action& action) {
    // 获取加杠动作的目标玩家。
    auto& p = players_[current_player_];
    // 获取加杠动作的目标牌种。
    int tt = action.target;
    // 获取加杠动作的目标牌。
    int tid = action.tile;

    // 查找碰动作的面子并升级为加杠动作。
    for (auto& m : p.melds) {
        if (m.type == MeldType::Pon && m.first_tile_type() == tt) {
            // 设置加杠动作的面子类型。
            m.type = MeldType::Kakan;
            // 设置加杠动作的面子牌。
            m.tiles[3] = static_cast<uint8_t>(tid);
            // 设置加杠动作的面子牌数。
            m.tile_count = 4;
            // 跳出循环。
            break;
        }
    }

    // 移除加杠动作的目标牌。
    p.remove_tile(tid);
    // 增加总杠数。
    total_kan_count_ += 1;
    // 检查抢杠荣和。
    {
        // 统计总杠数。
        int total_kans = 0;
        // 统计有杠的玩家数。
        int players_with_kans = 0;
        // 统计最后一个有杠的玩家。
        int last_player_with_kans = -1;
        // 遍历所有玩家。
        for (int i = 0; i < 4; ++i) {
            // 统计该玩家的面子数。
            int kc = 0;
            // 遍历该玩家的面子。
            for (auto& m2 : players_[i].melds) {
                if (m2.is_kan()) kc += 1;
            }
            // 若该玩家有杠，则增加有杠的玩家数。
            if (kc > 0) {
                players_with_kans += 1;
                // 设置最后一个有杠的玩家。
                last_player_with_kans = i;
                // 增加总杠数。
            }
            total_kans += kc;
        }
        // 若总杠数大于等于 4，则检查四開槓。
        if (total_kans >= 4) {
            // 若只有一个玩家有杠，则检查该玩家是否有四个以上的杠。
            bool single_player_all_four = (players_with_kans == 1);
            if (single_player_all_four) {
                // 统计该玩家的面子数。
                int kc = 0;
                // 遍历该玩家的面子。
                for (auto& m2 : players_[last_player_with_kans].melds) {
                    // 若该玩家的面子为杠，则增加杠数。
                    if (m2.is_kan()) kc += 1;
                }
                // 若该玩家有四个以上的杠，则设置为 true。
                single_player_all_four = (kc >= 4);
            }
            // 若该玩家没有四个以上的杠，则流局。
            if (!single_player_all_four) {
                // 流局。
                return end_round_draw(DrawReason::FourKans);
            }
        }
    }
    // 揭示新的宝牌指示牌。
    wall_.reveal_new_dora();
    // 从岭上摸牌。
    int rinshan_tile = wall_.draw_rinshan();
    // 若岭上没有牌，则流局。
    if (rinshan_tile < 0) {
        // 流局。
        return end_round_draw(DrawReason::Exhaustive);
    }
    // 添加摸到的牌。
    p.add_tile(rinshan_tile);
    // 设置阶段为摸牌阶段。

    phase_ = Phase::AFTER_DRAW;
    // 生成摸牌动作。
    generate_draw_actions(current_player_);
    // 返回本步结果。
    return make_step_result();
}

StepResult Game::handle_riichi(const Action& action) {
    // 设置立直标记。
    pending_riichi_ = true;
    // 现在打出牌。
    // 打出牌。
    return handle_discard(action);
}

StepResult Game::handle_pass() {
    // 对河见送：若本可荣和（且当时未处于振听）却选择 Pass，则触发同巡振聴 /
    // 立直振聴（立直后见送则本局荣和永久关闭，仅可自摸）。
    if (phase_ == Phase::AFTER_DISCARD && last_discard_ >= 0) {
        const int passer = current_player_;
        const int dt = tile_type(last_discard_);
        if (can_ron(passer, dt) && !is_furiten(passer)) {
            auto& pp = players_[passer];
            if (pp.riichi) {
                pp.furiten_riichi_ron = true;
            } else {
                pp.furiten_same_turn = true;
            }
        }
    }

    // 检查是否有其他玩家可以继续行动。
    int next_player = (last_discard_player_ + 1) % 4;
    // 若岭上没有牌，则流局。
    if (wall_.is_empty()) {
        // 流局。
        return end_round_draw(DrawReason::Exhaustive);
    }

    // 摸牌。
    do_draw(next_player);
    // 返回本步结果。
    return make_step_result();
}

StepResult Game::handle_kyushukyuhai() {
    // 流局。
    return end_round_draw(DrawReason::Kyushukyuhai);
}

// -------- Can-do checks --------
// 检查是否可以自摸。
bool Game::can_tsumo(int player) const {
    auto& p = players_[player];
    int open_melds = static_cast<int>(p.melds.size());
    // 闭手张数必须是 3n+2（含摸入牌），无论是否有副露。
    if (p.hand.total() % 3 != 2) return false;
    // 副露感知的和牌判定。
    if (!p.hand.is_agari(open_melds)) return false;
    // 构建和牌上下文。
    WinContext ctx = build_win_context(player, tile_type(p.drawn_tile()), WinType::Tsumo);
    Hand full_hand = p.hand;
    // 查找最佳役种（带副露数量）。
    auto best = find_best_yaku(full_hand, ctx, open_melds);
    return best.eval.total_han > 0;
}

// 检查是否可以荣和。
bool Game::can_ron(int player, int tile_type_id) const {
    auto& p = players_[player];
    int open_melds = static_cast<int>(p.melds.size());
    Hand temp = p.hand;
    temp.add(tile_type_id);
    // 副露感知的和牌判定。
    if (!temp.is_agari(open_melds)) return false;

    WinContext ctx = build_win_context(player, tile_type_id, WinType::Ron);
    auto best = find_best_yaku(temp, ctx, open_melds);
    return best.eval.total_han > 0;
}

// 检查是否可以立直。
bool Game::can_riichi(int player) const {
    auto& p = players_[player];
    // 若该玩家已立直，则返回 false。
    if (p.riichi) return false;
    // 若该玩家不是门前清，则返回 false。
    if (!p.is_menzen()) return false;
    // 若该玩家分数小于立直棒押金，则返回 false。
    if (p.score < config_.riichi_deposit) return false;
    // 若岭上剩余牌数小于 4，则返回 false。
    if (wall_.remaining() < 4) return false;
    // 手牌张数必须是 3n+2（含摸入牌）才可能处于听牌状态。
    if (p.hand.total() % 3 != 2) return false;

    // 检查是否可以立直。
    // 遍历所有牌种。
    for (int t = 0; t < kNumTileTypes; t++) {
        // 若该玩家手牌中该牌种数量为 0，则跳过。
        if (p.hand.count(t) == 0) continue;
        // 创建临时手牌。
        Hand temp = p.hand;
        // 移除该牌种。
        temp.remove(t);
        // 若临时手牌的向听数为 0，则返回 true。
        if (temp.shanten() == 0) return true;
    }
    // 若没有找到可以立直的牌种，则返回 false。
    return false;
}

// 检查是否可以暗杠。
bool Game::can_ankan(int player) const {
    auto& p = players_[player];
    // 若岭上剩余牌数小于 1，则返回 false。
    if (wall_.remaining() < 1) return false;
    // 遍历所有牌种。
    for (int t = 0; t < kNumTileTypes; t++) {
        // 若该玩家手牌中该牌种数量为 4，则返回 true。
        if (p.hand.count(t) == 4) {
            // 若立直，则检查该牌是否在任何听牌结构中。
            if (p.riichi) {
                // 创建临时手牌。
                Hand temp = p.hand;
                // 移除该牌种。
                temp.remove(t);
                // 若临时手牌的向听数不为 0，则不添加暗杠动作。
                if (temp.shanten() != 0) continue;
            }
            // 添加暗杠动作。
            return true;
        }   
    }
    // 若没有找到可以暗杠的牌种，则返回 false。
    return false;
}

// 检查是否可以加杠。
bool Game::can_kakan(int player) const {
    auto& p = players_[player];
    if (p.riichi) return false;
    // 若岭上剩余牌数小于 1，则返回 false。
    if (wall_.remaining() < 1) return false;
    // 遍历所有副露。
    for (auto& m : p.melds) {
        // 若副露类型不为碰，则跳过。
        if (m.type == MeldType::Pon) {
            // 获取副露的牌种。
            int mt = m.first_tile_type();
            // 若手牌中该牌种有 1 张，则返回 true。
            if (p.hand.count(mt) >= 1) return true;
        }
    }
    // 若没有找到可以加杠的牌种，则返回 false。
    return false;
}

// 检查是否可以吃。
bool Game::can_chi(int player, int discard_tile) const {
    auto& p = players_[player];
    // 获取牌种。
    int dt = tile_type(discard_tile);
    // 若牌种不为字牌，则返回 false。
    if (!is_suit(dt)) return false;
    // 若该玩家已立直，则返回 false。
    if (p.riichi) return false;
    // 获取牌种的数字。
    int num = number_of(dt);
    // 检查 3 种模式。
    if (num >= 2 && p.hand.count(dt - 2) > 0 && p.hand.count(dt - 1) > 0) return true;
    // 若牌种数量大于等于 1，且牌种数量小于等于 7，且手牌中该牌种有 1 张，则返回 true。
    if (num >= 1 && num <= 7 && p.hand.count(dt - 1) > 0 && p.hand.count(dt + 1) > 0) return true;
    // 若牌种数量小于等于 6，且手牌中该牌种有 1 张，则返回 true。
    if (num <= 6 && p.hand.count(dt + 1) > 0 && p.hand.count(dt + 2) > 0) return true;
    return false;
}

// 检查是否可以碰。
bool Game::can_pon(int player, int discard_tile) const {
    auto& p = players_[player];
    if (p.riichi) return false;
    // 获取牌种。
    int dt = tile_type(discard_tile);
    // 若手牌中该牌种数量大于等于 2，则返回 true。
    return p.hand.count(dt) >= 2;
}

// 检查是否可以明杠。
bool Game::can_minkan(int player, int discard_tile) const {
    auto& p = players_[player];
    if (p.riichi) return false;
    // 若岭上剩余牌数小于 1，则返回 false。
    if (wall_.remaining() < 1) return false;
    // 获取牌种。
    int dt = tile_type(discard_tile);
    // 若手牌中该牌种数量大于等于 3，则返回 true。
    return p.hand.count(dt) >= 3;
}

// 检查是否可以九种九牌。
bool Game::check_kyushukyuhai(int player) const {
    // 若当前回合数大于 4，则返回 false。
    if (turn_count_ > 4) return false;
    // 若第一轮未中断，则返回 false。
    if (!first_uninterrupted_turn_) return false;
    // 获取玩家。
    auto& p = players_[player];
    // 若玩家有副露，则返回 false。
    if (!p.discards.empty()) return false;

    // 统计幺九牌种数。
    int yaochuu_kinds = 0;
    // 遍历所有幺九牌种。
    for (int i = 0; i < kNumYaochuu; i++) {
        if (p.hand.count(kYaochuuTypes[i]) > 0) yaochuu_kinds += 1;
    }
    // 若幺九牌种数大于等于 9，则返回 true。
    return yaochuu_kinds >= 9;
}

// 检查是否为振听。
bool Game::is_furiten(int player) const {
    const auto& p = players_[player];
    int open_melds = static_cast<int>(p.melds.size());

    // 副露感知的听牌判定：开放手玩家也需要走振听检查。
    if (!p.hand.is_tenpai(open_melds)) {
        return false;
    }

    if (p.furiten_same_turn || p.furiten_riichi_ron) {
        return true;
    }

    // 获取玩家当前真实的和牌种集合（带副露感知）。
    const auto waits = p.hand.waiting_tiles(open_melds);
    if (waits.empty()) {
        return false;
    }

    // 自家河中出现过的牌种
    std::array<bool, kNumTileTypes> discard_types{};
    discard_types.fill(false);
    // 遍历玩家牌河中的所有牌。
    for (int tid : p.discards) {
        // 获取牌种 ID。
        int tt = tile_type(tid);
        // 若牌种 ID 有效，则设置为 true。
        if (tt >= 0 && tt < kNumTileTypes) {
            discard_types[tt] = true;
        }
    }

    // 若任一等待牌种已在自家河中出现，则为振听。
    // 遍历所有等待牌种。
    for (int wt : waits) {
        // 若等待牌种 ID 有效，且已在自家河中出现，则返回 true。
        if (wt >= 0 && wt < kNumTileTypes && discard_types[wt]) {
            return true;
        }
    }

    // 若没有找到振听的等待牌种，则返回 false。
    return false;
}

// 获取玩家可以荣和的等待牌种。
std::vector<int> Game::ron_waiting_tiles(int player) const {
    std::vector<int> waits;
    // is_furiten 与 t 无关，提到循环外只算一次。
    if (is_furiten(player)) return waits;
    for (int t = 0; t < kNumTileTypes; ++t) {
        if (can_ron(player, t)) {
            waits.push_back(t);
        }
    }
    return waits;
}

// 构建和牌上下文。
WinContext Game::build_win_context(int player, int win_tile_type, WinType win_type) const {
    WinContext ctx;
    // 和牌方式。
    ctx.win_type = win_type;
    // 和牌所用的牌的牌种类。
    ctx.win_tile = win_tile_type;
    // 场风。
    ctx.round_wind = round_wind_;
    // 自风。
    ctx.seat_wind = players_[player].seat_wind;
    // 是否门前清。
    ctx.is_menzen = players_[player].is_menzen();
    // 是否立直。
    ctx.is_riichi = players_[player].riichi;
    // 是否双立直。
    ctx.is_double_riichi = players_[player].double_riichi;
    // 是否一发。
    ctx.is_ippatsu = players_[player].ippatsu;
    // 是否海底捞月（自摸最后一张山牌）/ 河底捞鱼（荣和最后一张河牌）。
    // 两者互斥：墙空时仅按 win_type 选其一。
    bool wall_empty = wall_.is_empty() || wall_.remaining() == 0;
    ctx.is_haitei = wall_empty && win_type == WinType::Tsumo;
    ctx.is_houtei = wall_empty && win_type == WinType::Ron;
    // 是否天和。
    ctx.is_tenhou = (player == dealer() && turn_count_ <= 1 && first_uninterrupted_turn_ &&
                     win_type == WinType::Tsumo);
    // 是否地和。
    ctx.is_chiihou = (player != dealer() && turn_count_ <= 4 && first_uninterrupted_turn_ &&
                      win_type == WinType::Tsumo && players_[player].discards.empty());
    // 已经公开的副露。
    ctx.open_melds = players_[player].melds;
    // 返回和牌上下文。
    return ctx;
}

// -------- Round/game end --------

// 结束一局和牌。
StepResult Game::end_round_win(int winner, int loser, bool is_tsumo, int win_tile) {
    auto& wp = players_[winner];
    int open_melds = static_cast<int>(wp.melds.size());
    int win_tile_type = tile_type(win_tile);
    Hand full_hand = wp.hand;
    if (!is_tsumo) {
        full_hand.add(win_tile_type);
    }

    WinContext ctx = build_win_context(winner, win_tile_type,
                                       is_tsumo ? WinType::Tsumo : WinType::Ron);

    // 查找最佳役种（带副露数）。
    BestYakuResult best = find_best_yaku(full_hand, ctx, open_melds);
    // 获取庄家。
    bool is_dealer_win = (winner == dealer());

    // 计算分数。
    ScoreResult score = calculate_score(best, ctx, is_dealer_win, honba_, riichi_sticks_, config_);

    // 创建本步结果。
    StepResult sr;
    // 设置本步结果为一局结束。
    sr.round_over = true;
    // 设置本步结果为和牌。
    sr.round_result.is_draw = false;
    // 添加赢家。
    sr.round_result.winners.push_back(winner);

    // 填充分数细节。
    sr.round_result.han = score.han;
    sr.round_result.fu = score.fu;
    // 设置本步结果为基础点数。
    sr.round_result.base_points = score.base_points;
    // 设置本步结果为总点数。
    sr.round_result.total_points = score.total_points;
    // 设置本步结果为役满。
    sr.round_result.is_yakuman = score.is_yakuman;
    // 设置本步结果为役满数量。
    sr.round_result.yakuman_count = score.yakuman_count;
    // 设置本步结果为限制名称。
    sr.round_result.limit_name = score.limit_name;
    // 设置本步结果为役种。
    sr.round_result.yakus = best.eval.yakus;
    // 设置本步结果为和牌方式。
    sr.round_result.is_tsumo = is_tsumo;
    // 设置本步结果为赢家。
    sr.round_result.winner = winner;
    // 设置本步结果为放铳玩家。
    sr.round_result.loser = is_tsumo ? -1 : loser;

    // 若为自摸，则计算分数。
    if (is_tsumo) {
        // 遍历所有玩家。
        for (int i = 0; i < 4; i++) {
            // 若该玩家为赢家，则设置该玩家应得的点数。
            if (i == winner) {
                // 设置该玩家应得的点数。
                sr.round_result.score_changes[i] = score.total_points;
            } else if (is_dealer_win) {
                // 计算该玩家应得的点数。
                int honba_each = config_.honba_bonus / 3;
                int pay = score.ko_payment + honba_ * honba_each;
                // 设置该玩家应得的点数。
                sr.round_result.score_changes[i] = -pay;
            } else {
                // 计算该玩家应得的点数。
                int honba_each = config_.honba_bonus / 3;
                int pay = (i == dealer()) ?
                    score.oya_payment + honba_ * honba_each :
                    score.ko_payment + honba_ * honba_each;
                // 设置该玩家应得的点数。
                sr.round_result.score_changes[i] = -pay;
            }
        }
    } else {
        // 添加放铳玩家。
        sr.round_result.losers.push_back(loser);
        // 赢家收到 score.total_points = 基础点*4 + honba_bonus + riichi_bonus；
        sr.round_result.score_changes[winner] = score.total_points;
        // 但 riichi_bonus 来自牌池（已在立直宣告时从立直玩家自身扣除并入池），
        // 点炮者只承担"基础点 + 本场费"，不再额外为牌池埋单，否则点棒守恒会被破坏。
        int riichi_bonus = riichi_sticks_ * config_.riichi_deposit;
        sr.round_result.score_changes[loser] = -(score.total_points - riichi_bonus);
    }

    // 应用分数。
    for (int i = 0; i < 4; i++) {
        players_[i].score += sr.round_result.score_changes[i];
    }
    // 重置立直棒。
    riichi_sticks_ = 0;

    // 庄家是否连庄？
    bool dealer_repeat = (winner == dealer());
    sr.round_result.dealer_repeat = dealer_repeat;

    // 推进一局。
    advance_round(dealer_repeat);
    // 检查游戏是否结束。
    sr.game_over = check_game_end();
    // 若游戏结束，则设置阶段为整个对局结束。
    if (sr.game_over) {
        phase_ = Phase::GAME_OVER;
    // 若游戏未结束，则重新开始一局。
    } else {
        start_round();
    }

    // 返回本步结果。
    return sr;
}

// 结束一局流局。
StepResult Game::end_round_draw(DrawReason reason) {
    // 创建本步结果。
    StepResult sr;
    // 设置本步结果为流局。
    sr.round_over = true;
    // 设置本步结果为流局。
    sr.round_result.is_draw = true;
    // 设置本步结果为流局类型。
    sr.round_result.draw_type = draw_reason_to_string(reason);

    if (reason == DrawReason::Exhaustive) {
        // 副露感知的听牌判定：开放手玩家也按副露数走 shanten_with_open_melds。
        auto player_is_tenpai = [&](int idx) {
            const auto& pp = players_[idx];
            return pp.hand.is_tenpai(static_cast<int>(pp.melds.size()));
        };

        int tenpai_count = 0;
        bool dealer_tenpai = false;
        for (int i = 0; i < 4; i++) {
            if (player_is_tenpai(i)) {
                tenpai_count += 1;
                if (i == dealer()) dealer_tenpai = true;
            }
        }

        // 听牌罚符（noten penalty）。
        if (tenpai_count > 0 && tenpai_count < 4) {
            int pay_total = config_.exhaustive_draw_penalty;
            int receive_each = pay_total / tenpai_count;
            int pay_each = pay_total / (4 - tenpai_count);
            for (int i = 0; i < 4; i++) {
                if (player_is_tenpai(i)) {
                    sr.round_result.score_changes[i] = receive_each;
                } else {
                    sr.round_result.score_changes[i] = -pay_each;
                }
            }
        }

        // 遍历所有玩家。
        for (int i = 0; i < 4; i++) {
            // 增加该玩家应得的点数。
            players_[i].score += sr.round_result.score_changes[i];
        }

        // 设置本步结果为庄家听牌。
        sr.round_result.dealer_repeat = dealer_tenpai;
        // 推进一局。
        advance_round(dealer_tenpai);
    } else {
        // 其他流局：庄家连庄，保持本场。
        sr.round_result.dealer_repeat = true;
        honba_ += 1;
    }

    // 检查游戏是否结束。
    sr.game_over = check_game_end();
    // 若游戏结束，则设置阶段为整个对局结束。
    if (sr.game_over) {
        phase_ = Phase::GAME_OVER;
    // 若游戏未结束，则重新开始一局。
    } else {
        start_round();
    }

    return sr;
}

// 推进一局。
void Game::advance_round(bool dealer_repeat) {
    // 若庄家连庄，则增加本场。
    if (dealer_repeat) {
        // 增加本场。
        honba_ += 1;
    } else {
        // 增加局数。
        round_number_ += 1;
        // 若局数为 4 的倍数，则增加场风。
        if (round_number_ % 4 == 0) {
            // 增加场风。
            round_wind_ += 1;
        }
        // 重置本场。
        honba_ = 0;
    }
}

// 检查游戏是否结束。
bool Game::check_game_end() const {
    // 若场风大于等于 2，则游戏结束。
    // Hanchan: East + South = 8 rounds
    if (round_wind_ >= config_.round_wind_limit) {
        return true;
    }
    // 若任意玩家分数小于 0，则游戏结束（可配置）。
    if (config_.end_on_negative) {
        for (int i = 0; i < 4; i++) {
            if (players_[i].score < 0) return true;
        }
    }
    // 若游戏未结束，则返回 false。
    return false;
}

// 创建本步结果。
StepResult Game::make_step_result(bool round_over, bool game_over) {
    StepResult sr;
    // 设置本步结果为一局结束。
    sr.round_over = round_over;
    // 设置本步结果为游戏结束。
    sr.game_over = game_over || (phase_ == Phase::GAME_OVER);
    // 返回本步结果。
    return sr;
}
} // namespace mahjong
