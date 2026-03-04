#include "game.h"
#include <algorithm>
#include <cassert>
#include <set>

namespace mahjong {

Game::Game() : rng_(std::random_device{}()) {}
Game::Game(uint64_t seed) : rng_(seed) {}

void Game::reset() {
    round_wind_ = 0;
    round_number_ = 0;
    honba_ = 0;
    riichi_sticks_ = 0;
    for (int i = 0; i < 4; i++) {
        players_[i].score = 25000;
    }
    start_round();
}

void Game::reset_with_wall(const std::vector<int>& tiles) {
    // 初始化整场对局的状态，与 reset 保持一致
    round_wind_ = 0;
    round_number_ = 0;
    honba_ = 0;
    riichi_sticks_ = 0;
    for (int i = 0; i < 4; i++) {
        players_[i].score = 25000;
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

    deal_tiles();
    do_draw(dealer());
}

std::array<int, 4> Game::get_scores() const {
    return {players_[0].score, players_[1].score, players_[2].score, players_[3].score};
}

// -------- 一局（Round）的生命周期 --------

void Game::start_round() {
    wall_ = Wall();
    wall_.shuffle(rng_);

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

    deal_tiles();
    do_draw(dealer());
}

void Game::deal_tiles() {
    for (int round = 0; round < 3; round++) {
        for (int p = 0; p < 4; p++) {
            int who = (dealer() + p) % 4;
            for (int t = 0; t < 4; t++) {
                int tid = wall_.draw();
                players_[who].add_tile(tid);
            }
        }
    }
    for (int p = 0; p < 4; p++) {
        int who = (dealer() + p) % 4;
        int tid = wall_.draw();
        players_[who].add_tile(tid);
    }
}

void Game::do_draw(int player) {
    int tid = wall_.draw();
    if (tid < 0) {
        // Wall exhausted - exhaustive draw
        auto result = end_round_draw("荒牌流局");
        phase_ = result.game_over ? Phase::GAME_OVER : Phase::ROUND_START;
        return;
    }
    players_[player].add_tile(tid);
    current_player_ = player;
    turn_count_ += 1;
    generate_draw_actions(player);
    phase_ = Phase::AFTER_DRAW;
}

// -------- 合法动作生成（摸牌后/打牌后）--------

void Game::generate_draw_actions(int player) {
    legal_actions_.clear();
    auto& p = players_[player];

    // Tsumo
    if (can_tsumo(player)) {
        Action a;
        a.type = ActionType::Tsumo;
        legal_actions_.push_back(a);
    }

    // Kyushukyuhai
    if (check_kyushukyuhai(player)) {
        Action a;
        a.type = ActionType::Kyushukyuhai;
        legal_actions_.push_back(a);
    }

    // Ankan
    if (can_ankan(player)) {
        for (int t = 0; t < kNumTileTypes; t++) {
            if (p.hand.count(t) == 4) {
                if (p.riichi) {
                    // During riichi, can only ankan if it doesn't change waiting tiles
                    Hand temp = p.hand;
                    temp.remove(t); temp.remove(t); temp.remove(t); temp.remove(t);
                    temp.add(t); // leave one hypothetical, actually we check tenpai structure
                    // Simplified: allow ankan during riichi only if the tile isn't in any waiting
                    // For now, allow it (TODO: strict check)
                }
                Action a;
                a.type = ActionType::Ankan;
                a.target = t;
                // Find 4 tile_ids for this type
                for (auto tid : p.hand_tiles) {
                    if (tile_type(tid) == t) {
                        if (a.tile == -1) a.tile = tid;
                    }
                }
                legal_actions_.push_back(a);
            }
        }
    }

    // Kakan
    if (can_kakan(player)) {
        for (auto& m : p.melds) {
            if (m.type != MeldType::Pon) continue;
            int mt = m.first_tile_type();
            if (p.hand.count(mt) >= 1) {
                Action a;
                a.type = ActionType::Kakan;
                a.target = mt;
                for (auto tid : p.hand_tiles) {
                    if (tile_type(tid) == mt) { a.tile = tid; break; }
                }
                legal_actions_.push_back(a);
            }
        }
    }

    // Riichi + Discard
    if (can_riichi(player)) {
        std::set<int> riichi_types;
        for (auto tid : p.hand_tiles) {
            int tt = tile_type(tid);
            if (riichi_types.count(tt)) continue;
            Hand temp = p.hand;
            temp.remove(tt);
            if (temp.shanten() == 0) {
                riichi_types.insert(tt);
                Action a;
                a.type = ActionType::Riichi;
                a.tile = tid;
                legal_actions_.push_back(a);
            }
        }
    }

    // Discard
    if (p.riichi) {
        // Must tsumogiri during riichi
        Action a;
        a.type = ActionType::Discard;
        a.tile = p.drawn_tile();
        legal_actions_.push_back(a);
    } else {
        std::set<int> discard_types;
        for (auto tid : p.hand_tiles) {
            int tt = tile_type(tid);
            if (discard_types.count(tt)) continue;
            discard_types.insert(tt);
            Action a;
            a.type = ActionType::Discard;
            a.tile = tid;
            legal_actions_.push_back(a);
        }
    }
}

void Game::generate_discard_after_call(int player) {
    legal_actions_.clear();
    auto& p = players_[player];

    std::set<int> discard_types;
    for (auto tid : p.hand_tiles) {
        int tt = tile_type(tid);
        if (discard_types.count(tt)) continue;
        discard_types.insert(tt);
        Action a;
        a.type = ActionType::Discard;
        a.tile = tid;
        legal_actions_.push_back(a);
    }
}

void Game::generate_call_actions(int discarding_player, int discard_tile) {
    legal_actions_.clear();
    int dt = tile_type(discard_tile);

    // Check each player for possible calls, in priority order
    // We'll present decisions one at a time. Start with Ron (highest priority)
    // Then Pon/Kan, then Chi

    // Find the next player who can act
    for (int offset = 1; offset <= 3; offset++) {
        int p = (discarding_player + offset) % 4;

        // Ron
        if (can_ron(p, dt) && !is_furiten(p)) {
            Action a;
            a.type = ActionType::Ron;
            a.tile = discard_tile;
            legal_actions_.push_back(a);
        }
    }

    // Pon (any player)
    for (int offset = 1; offset <= 3; offset++) {
        int p = (discarding_player + offset) % 4;
        if (can_pon(p, discard_tile)) {
            Action a;
            a.type = ActionType::Pon;
            a.tile = discard_tile;
            a.target = p;
            legal_actions_.push_back(a);
        }
    }

    // Minkan (any player)
    for (int offset = 1; offset <= 3; offset++) {
        int p = (discarding_player + offset) % 4;
        if (can_minkan(p, discard_tile)) {
            Action a;
            a.type = ActionType::Minkan;
            a.tile = discard_tile;
            a.target = p;
            legal_actions_.push_back(a);
        }
    }

    // Chi (shimocha only)
    int shimocha = (discarding_player + 1) % 4;
    if (can_chi(shimocha, discard_tile)) {
        int dt_type = tile_type(discard_tile);
        int num = number_of(dt_type);
        int suit_base = (dt_type / 9) * 9;

        // Check all possible chi patterns
        // Pattern: dt is rightmost (need dt-2, dt-1)
        if (num >= 2 && players_[shimocha].hand.count(dt_type - 2) > 0 &&
            players_[shimocha].hand.count(dt_type - 1) > 0) {
            Action a;
            a.type = ActionType::Chi;
            a.tile = discard_tile;
            a.target = dt_type - 2;  // first tile of sequence
            legal_actions_.push_back(a);
        }
        // Pattern: dt is middle (need dt-1, dt+1)
        if (num >= 1 && num <= 7 &&
            players_[shimocha].hand.count(dt_type - 1) > 0 &&
            players_[shimocha].hand.count(dt_type + 1) > 0) {
            Action a;
            a.type = ActionType::Chi;
            a.tile = discard_tile;
            a.target = dt_type - 1;
            legal_actions_.push_back(a);
        }
        // Pattern: dt is leftmost (need dt+1, dt+2)
        if (num <= 6 && players_[shimocha].hand.count(dt_type + 1) > 0 &&
            players_[shimocha].hand.count(dt_type + 2) > 0) {
            Action a;
            a.type = ActionType::Chi;
            a.tile = discard_tile;
            a.target = dt_type;
            legal_actions_.push_back(a);
        }
    }

    // Always can pass
    Action pass;
    pass.type = ActionType::Pass;
    legal_actions_.push_back(pass);

    // Find highest priority player for this decision
    if (!legal_actions_.empty()) {
        // Priority: Ron > Pon/Kan > Chi > Pass
        for (auto& a : legal_actions_) {
            if (a.type == ActionType::Ron) {
                // Find the Ron player
                for (int offset = 1; offset <= 3; offset++) {
                    int p = (discarding_player + offset) % 4;
                    if (can_ron(p, dt) && !is_furiten(p)) {
                        current_player_ = p;
                        return;
                    }
                }
            }
        }

        // Filter to just the current player's actions
        // For simplicity, present all options to the first eligible player
        // with the highest priority action
        for (auto& a : legal_actions_) {
            if (a.type == ActionType::Pon || a.type == ActionType::Minkan) {
                current_player_ = a.target;
                break;
            }
            if (a.type == ActionType::Chi) {
                current_player_ = shimocha;
                break;
            }
        }
    }

    // Filter actions to only those for current_player_
    std::vector<Action> filtered;
    for (auto& a : legal_actions_) {
        if (a.type == ActionType::Pass) {
            filtered.push_back(a);
        } else if (a.type == ActionType::Ron && can_ron(current_player_, dt) && !is_furiten(current_player_)) {
            filtered.push_back(a);
        } else if ((a.type == ActionType::Pon || a.type == ActionType::Minkan) && a.target == current_player_) {
            filtered.push_back(a);
        } else if (a.type == ActionType::Chi && current_player_ == shimocha) {
            filtered.push_back(a);
        }
    }
    legal_actions_ = filtered;

    // If only Pass, skip call phase
    if (legal_actions_.size() == 1 && legal_actions_[0].type == ActionType::Pass) {
        // No calls possible, advance to next draw
        int next = (discarding_player + 1) % 4;
        if (wall_.is_empty()) {
            auto result = end_round_draw("荒牌流局");
            if (result.game_over) {
                phase_ = Phase::GAME_OVER;
            } else {
                start_round();
            }
            return;
        }
        do_draw(next);
    }
}

// -------- Step --------

StepResult Game::step(const Action& action) {
    StepResult sr;

    switch (action.type) {
        case ActionType::Discard:
            sr = handle_discard(action);
            break;
        case ActionType::Tsumo:
            sr = handle_tsumo();
            break;
        case ActionType::Ron:
            sr = handle_ron(current_player_, last_discard_player_, last_discard_);
            break;
        case ActionType::Chi:
            sr = handle_chi(action);
            break;
        case ActionType::Pon:
            sr = handle_pon(action);
            break;
        case ActionType::Ankan:
            sr = handle_ankan(action);
            break;
        case ActionType::Minkan:
            sr = handle_minkan(action);
            break;
        case ActionType::Kakan:
            sr = handle_kakan(action);
            break;
        case ActionType::Riichi:
            sr = handle_riichi(action);
            break;
        case ActionType::Pass:
            sr = handle_pass();
            break;
        case ActionType::Kyushukyuhai:
            sr = handle_kyushukyuhai();
            break;
        default:
            break;
    }

    return sr;
}

// -------- Action handlers --------

StepResult Game::handle_discard(const Action& action) {
    auto& p = players_[current_player_];
    int tid = action.tile;
    bool is_tsumogiri = (tid == p.drawn_tile());

    p.remove_tile(tid);
    p.discards.push_back(tid);
    p.tsumogiri.push_back(is_tsumogiri);
    p.after_riichi.push_back(p.riichi);
    p.set_drawn_tile(-1);

    last_discard_ = tid;
    last_discard_player_ = current_player_;

    if (pending_riichi_) {
        p.riichi = true;
        if (turn_count_ <= 4 && first_uninterrupted_turn_) {
            p.double_riichi = true;
        }
        p.ippatsu = true;
        p.riichi_discard_index = static_cast<int>(p.discards.size()) - 1;
        p.score -= 1000;
        riichi_sticks_ += 1;
        pending_riichi_ = false;
    }

    // Cancel ippatsu for current player (they just discarded)
    // Ippatsu is cancelled for everyone when a call happens or after their next draw
    for (int i = 0; i < 4; i++) {
        if (i != current_player_ && players_[i].ippatsu) {
            // ippatsu is valid until their next discard opportunity
        }
    }

    first_uninterrupted_turn_ = first_uninterrupted_turn_ && (turn_count_ <= 4);

    // Check for calls on this discard
    phase_ = Phase::AFTER_DISCARD;
    generate_call_actions(current_player_, tid);

    return make_step_result();
}

StepResult Game::handle_tsumo() {
    int player = current_player_;
    int win_tile = players_[player].drawn_tile();
    return end_round_win(player, -1, true, win_tile);
}

StepResult Game::handle_ron(int winner, int loser, int tile) {
    return end_round_win(winner, loser, false, tile);
}

StepResult Game::handle_chi(const Action& action) {
    int player = (last_discard_player_ + 1) % 4;  // shimocha
    auto& p = players_[player];
    int dt = tile_type(action.tile);
    int seq_start = action.target;

    // Cancel ippatsu for all players
    for (int i = 0; i < 4; i++) players_[i].ippatsu = false;
    first_uninterrupted_turn_ = false;

    // Remove from discarding player's river
    // (already removed from hand, tile is in discard pile)

    // Build meld
    Meld m;
    m.type = MeldType::Chi;
    m.called_tile = static_cast<uint8_t>(action.tile);
    m.from_who = 3; // kamicha (left player)
    m.tile_count = 3;
    m.tiles[0] = static_cast<uint8_t>(action.tile);

    int idx = 1;
    for (int tt = seq_start; tt < seq_start + 3; tt++) {
        if (tt == dt) continue;
        for (auto it = p.hand_tiles.begin(); it != p.hand_tiles.end(); ++it) {
            if (tile_type(*it) == tt) {
                m.tiles[idx] = static_cast<uint8_t>(*it);
                idx += 1;
                p.remove_tile(*it);
                break;
            }
        }
    }

    p.melds.push_back(m);
    current_player_ = player;
    phase_ = Phase::AFTER_CHI_PON;
    generate_discard_after_call(player);

    return make_step_result();
}

StepResult Game::handle_pon(const Action& action) {
    int player = action.target;
    auto& p = players_[player];
    int dt = tile_type(action.tile);

    for (int i = 0; i < 4; i++) players_[i].ippatsu = false;
    first_uninterrupted_turn_ = false;

    Meld m;
    m.type = MeldType::Pon;
    m.called_tile = static_cast<uint8_t>(action.tile);
    m.from_who = static_cast<uint8_t>((last_discard_player_ - player + 4) % 4);
    m.tile_count = 3;
    m.tiles[0] = static_cast<uint8_t>(action.tile);

    int idx = 1;
    int count = 0;
    for (auto it = p.hand_tiles.begin(); it != p.hand_tiles.end() && count < 2;) {
        if (tile_type(*it) == dt) {
            m.tiles[idx] = static_cast<uint8_t>(*it);
            idx += 1;
            count += 1;
            p.hand.remove(dt);
            it = p.hand_tiles.erase(it);
        } else {
            ++it;
        }
    }

    p.melds.push_back(m);
    current_player_ = player;
    phase_ = Phase::AFTER_CHI_PON;
    generate_discard_after_call(player);

    return make_step_result();
}

StepResult Game::handle_ankan(const Action& action) {
    auto& p = players_[current_player_];
    int tt = action.target;

    Meld m;
    m.type = MeldType::Ankan;
    m.from_who = 0;
    m.tile_count = 4;

    int idx = 0;
    for (auto it = p.hand_tiles.begin(); it != p.hand_tiles.end();) {
        if (tile_type(*it) == tt && idx < 4) {
            m.tiles[idx] = static_cast<uint8_t>(*it);
            idx += 1;
            p.hand.remove(tt);
            it = p.hand_tiles.erase(it);
        } else {
            ++it;
        }
    }
    m.called_tile = m.tiles[0];
    p.melds.push_back(m);

    total_kan_count_ += 1;
    // Suukaikan (四開槓): abortive draw when four kans are formed
    // by multiple players. If a single player has all four kans,
    // the hand continues to allow the Suukantsu yakuman.
    {
        int total_kans = 0;
        int players_with_kans = 0;
        int last_player_with_kans = -1;
        for (int i = 0; i < 4; ++i) {
            int kc = 0;
            for (auto& m2 : players_[i].melds) {
                if (m2.is_kan()) kc += 1;
            }
            if (kc > 0) {
                players_with_kans += 1;
                last_player_with_kans = i;
            }
            total_kans += kc;
        }
        if (total_kans >= 4) {
            bool single_player_all_four = (players_with_kans == 1);
            if (single_player_all_four) {
                int kc = 0;
                for (auto& m2 : players_[last_player_with_kans].melds) {
                    if (m2.is_kan()) kc += 1;
                }
                single_player_all_four = (kc >= 4);
            }
            if (!single_player_all_four) {
                return end_round_draw("四開槓");
            }
        }
    }
    wall_.reveal_new_dora();

    // Draw from rinshan
    int rinshan_tile = wall_.draw_rinshan();
    if (rinshan_tile < 0) {
        return end_round_draw("荒牌流局");
    }
    p.add_tile(rinshan_tile);

    phase_ = Phase::AFTER_DRAW;
    generate_draw_actions(current_player_);

    return make_step_result();
}

StepResult Game::handle_minkan(const Action& action) {
    int player = action.target;
    auto& p = players_[player];
    int dt = tile_type(action.tile);

    for (int i = 0; i < 4; i++) players_[i].ippatsu = false;
    first_uninterrupted_turn_ = false;

    Meld m;
    m.type = MeldType::Minkan;
    m.called_tile = static_cast<uint8_t>(action.tile);
    m.from_who = static_cast<uint8_t>((last_discard_player_ - player + 4) % 4);
    m.tile_count = 4;
    m.tiles[0] = static_cast<uint8_t>(action.tile);

    int idx = 1;
    int count = 0;
    for (auto it = p.hand_tiles.begin(); it != p.hand_tiles.end() && count < 3;) {
        if (tile_type(*it) == dt) {
            m.tiles[idx] = static_cast<uint8_t>(*it);
            idx += 1;
            count += 1;
            p.hand.remove(dt);
            it = p.hand_tiles.erase(it);
        } else {
            ++it;
        }
    }

    p.melds.push_back(m);

    total_kan_count_ += 1;
    {
        int total_kans = 0;
        int players_with_kans = 0;
        int last_player_with_kans = -1;
        for (int i = 0; i < 4; ++i) {
            int kc = 0;
            for (auto& m2 : players_[i].melds) {
                if (m2.is_kan()) kc += 1;
            }
            if (kc > 0) {
                players_with_kans += 1;
                last_player_with_kans = i;
            }
            total_kans += kc;
        }
        if (total_kans >= 4) {
            bool single_player_all_four = (players_with_kans == 1);
            if (single_player_all_four) {
                int kc = 0;
                for (auto& m2 : players_[last_player_with_kans].melds) {
                    if (m2.is_kan()) kc += 1;
                }
                single_player_all_four = (kc >= 4);
            }
            if (!single_player_all_four) {
                return end_round_draw("四開槓");
            }
        }
    }
    wall_.reveal_new_dora();

    int rinshan_tile = wall_.draw_rinshan();
    if (rinshan_tile < 0) {
        return end_round_draw("荒牌流局");
    }
    p.add_tile(rinshan_tile);

    current_player_ = player;
    phase_ = Phase::AFTER_DRAW;
    generate_draw_actions(player);

    return make_step_result();
}

StepResult Game::handle_kakan(const Action& action) {
    auto& p = players_[current_player_];
    int tt = action.target;
    int tid = action.tile;

    // Find the pon meld and upgrade
    for (auto& m : p.melds) {
        if (m.type == MeldType::Pon && m.first_tile_type() == tt) {
            m.type = MeldType::Kakan;
            m.tiles[3] = static_cast<uint8_t>(tid);
            m.tile_count = 4;
            break;
        }
    }

    p.remove_tile(tid);
    total_kan_count_ += 1;

    // Check for chankan ron from other players
    // (simplified: skip chankan for now, just continue)

    {
        int total_kans = 0;
        int players_with_kans = 0;
        int last_player_with_kans = -1;
        for (int i = 0; i < 4; ++i) {
            int kc = 0;
            for (auto& m2 : players_[i].melds) {
                if (m2.is_kan()) kc += 1;
            }
            if (kc > 0) {
                players_with_kans += 1;
                last_player_with_kans = i;
            }
            total_kans += kc;
        }
        if (total_kans >= 4) {
            bool single_player_all_four = (players_with_kans == 1);
            if (single_player_all_four) {
                int kc = 0;
                for (auto& m2 : players_[last_player_with_kans].melds) {
                    if (m2.is_kan()) kc += 1;
                }
                single_player_all_four = (kc >= 4);
            }
            if (!single_player_all_four) {
                return end_round_draw("四開槓");
            }
        }
    }
    wall_.reveal_new_dora();
    int rinshan_tile = wall_.draw_rinshan();
    if (rinshan_tile < 0) {
        return end_round_draw("荒牌流局");
    }
    p.add_tile(rinshan_tile);

    phase_ = Phase::AFTER_DRAW;
    generate_draw_actions(current_player_);

    return make_step_result();
}

StepResult Game::handle_riichi(const Action& action) {
    pending_riichi_ = true;
    // Now discard the tile
    return handle_discard(action);
}

StepResult Game::handle_pass() {
    // Check if there are other players who can still act
    int next_player = (last_discard_player_ + 1) % 4;

    if (wall_.is_empty()) {
        return end_round_draw("荒牌流局");
    }

    do_draw(next_player);
    return make_step_result();
}

StepResult Game::handle_kyushukyuhai() {
    return end_round_draw("九種九牌");
}

// -------- Can-do checks --------

bool Game::can_tsumo(int player) const {
    auto& p = players_[player];
    if (p.hand.total() % 3 != 2) return false;
    if (!p.hand.is_agari()) return false;

    WinContext ctx = build_win_context(player, tile_type(p.drawn_tile()), WinType::Tsumo);
    Hand full_hand = p.hand;
    auto best = find_best_yaku(full_hand, ctx);
    return best.eval.total_han > 0;
}

bool Game::can_ron(int player, int tile_type_id) const {
    auto& p = players_[player];
    Hand temp = p.hand;
    temp.add(tile_type_id);
    if (!temp.is_agari()) return false;

    WinContext ctx = build_win_context(player, tile_type_id, WinType::Ron);
    auto best = find_best_yaku(temp, ctx);
    return best.eval.total_han > 0;
}

bool Game::can_riichi(int player) const {
    auto& p = players_[player];
    if (p.riichi) return false;
    if (!p.is_menzen()) return false;
    if (p.score < 1000) return false;
    if (wall_.remaining() < 4) return false;
    if (p.hand.total() % 3 != 2) return false;

    // Check if any discard leads to tenpai
    for (int t = 0; t < kNumTileTypes; t++) {
        if (p.hand.count(t) == 0) continue;
        Hand temp = p.hand;
        temp.remove(t);
        if (temp.shanten() == 0) return true;
    }
    return false;
}

bool Game::can_ankan(int player) const {
    auto& p = players_[player];
    if (wall_.remaining() < 1) return false;
    for (int t = 0; t < kNumTileTypes; t++) {
        if (p.hand.count(t) == 4) return true;
    }
    return false;
}

bool Game::can_kakan(int player) const {
    auto& p = players_[player];
    if (p.riichi) return false;
    if (wall_.remaining() < 1) return false;
    for (auto& m : p.melds) {
        if (m.type == MeldType::Pon) {
            int mt = m.first_tile_type();
            if (p.hand.count(mt) >= 1) return true;
        }
    }
    return false;
}

bool Game::can_chi(int player, int discard_tile) const {
    auto& p = players_[player];
    int dt = tile_type(discard_tile);
    if (!is_suit(dt)) return false;
    if (p.riichi) return false;

    int num = number_of(dt);
    // Check 3 patterns
    if (num >= 2 && p.hand.count(dt - 2) > 0 && p.hand.count(dt - 1) > 0) return true;
    if (num >= 1 && num <= 7 && p.hand.count(dt - 1) > 0 && p.hand.count(dt + 1) > 0) return true;
    if (num <= 6 && p.hand.count(dt + 1) > 0 && p.hand.count(dt + 2) > 0) return true;
    return false;
}

bool Game::can_pon(int player, int discard_tile) const {
    auto& p = players_[player];
    if (p.riichi) return false;
    int dt = tile_type(discard_tile);
    return p.hand.count(dt) >= 2;
}

bool Game::can_minkan(int player, int discard_tile) const {
    auto& p = players_[player];
    if (p.riichi) return false;
    if (wall_.remaining() < 1) return false;
    int dt = tile_type(discard_tile);
    return p.hand.count(dt) >= 3;
}

bool Game::check_kyushukyuhai(int player) const {
    if (turn_count_ > 4) return false;
    if (!first_uninterrupted_turn_) return false;
    auto& p = players_[player];
    if (!p.discards.empty()) return false;

    int yaochuu_kinds = 0;
    for (int i = 0; i < kNumYaochuu; i++) {
        if (p.hand.count(kYaochuuTypes[i]) > 0) yaochuu_kinds += 1;
    }
    return yaochuu_kinds >= 9;
}

bool Game::is_furiten(int player) const {
    const auto& p = players_[player];

    // 仅在当前处于听牌状态时才可能触发「自家河牌振听」
    if (!p.hand.is_tenpai()) {
        return false;
    }

    // 当前真实的和牌种集合
    const auto waits = p.hand.waiting_tiles();
    if (waits.empty()) {
        // 理论上 tenpai 时应该有等待牌，这里防御性返回不振听
        return false;
    }

    // 自家河中出现过的牌种
    std::array<bool, kNumTileTypes> discard_types{};
    discard_types.fill(false);
    for (int tid : p.discards) {
        int tt = tile_type(tid);
        if (tt >= 0 && tt < kNumTileTypes) {
            discard_types[tt] = true;
        }
    }

    // 若任一等待牌种已在自家河中出现，则为振听
    for (int wt : waits) {
        if (wt >= 0 && wt < kNumTileTypes && discard_types[wt]) {
            return true;
        }
    }

    return false;
}

std::vector<int> Game::ron_waiting_tiles(int player) const {
    std::vector<int> waits;
    for (int t = 0; t < kNumTileTypes; ++t) {
        if (can_ron(player, t) && !is_furiten(player)) {
            waits.push_back(t);
        }
    }
    return waits;
}

WinContext Game::build_win_context(int player, int win_tile_type, WinType win_type) const {
    WinContext ctx;
    // 和牌方式：自摸 / 荣和。
    ctx.win_type = win_type;
    // 和牌所用的牌的牌种类（0..33）。
    ctx.win_tile = win_tile_type;
    // 
    ctx.round_wind = round_wind_;
    ctx.seat_wind = players_[player].seat_wind;
    ctx.is_menzen = players_[player].is_menzen();
    ctx.is_riichi = players_[player].riichi;
    ctx.is_double_riichi = players_[player].double_riichi;
    ctx.is_ippatsu = players_[player].ippatsu;
    ctx.is_haitei = wall_.is_empty() || wall_.remaining() == 0;
    ctx.is_houtei = ctx.is_haitei;
    ctx.is_tenhou = (player == dealer() && turn_count_ <= 1 && first_uninterrupted_turn_ &&
                     win_type == WinType::Tsumo);
    ctx.is_chiihou = (player != dealer() && turn_count_ <= 4 && first_uninterrupted_turn_ &&
                      win_type == WinType::Tsumo && players_[player].discards.empty());
    ctx.open_melds = players_[player].melds;
    return ctx;
}

// -------- Round/game end --------

StepResult Game::end_round_win(int winner, int loser, bool is_tsumo, int win_tile) {
    auto& wp = players_[winner];
    int win_tile_type = tile_type(win_tile);

    Hand full_hand = wp.hand;
    if (!is_tsumo) {
        full_hand.add(win_tile_type);
    }

    WinContext ctx = build_win_context(winner, win_tile_type,
                                       is_tsumo ? WinType::Tsumo : WinType::Ron);

    BestYakuResult best = find_best_yaku(full_hand, ctx);
    bool is_dealer_win = (winner == dealer());

    ScoreResult score = calculate_score(best, ctx, is_dealer_win, honba_, riichi_sticks_);

    StepResult sr;
    sr.round_over = true;
    sr.round_result.is_draw = false;
    sr.round_result.winners.push_back(winner);

    // 填充分数细节（当前仅支持单人和牌）
    sr.round_result.han = score.han;
    sr.round_result.fu = score.fu;
    sr.round_result.base_points = score.base_points;
    sr.round_result.total_points = score.total_points;
    sr.round_result.is_yakuman = score.is_yakuman;
    sr.round_result.yakuman_count = score.yakuman_count;
    sr.round_result.limit_name = score.limit_name;
    sr.round_result.yakus = best.eval.yakus;
    sr.round_result.is_tsumo = is_tsumo;
    sr.round_result.winner = winner;
    sr.round_result.loser = is_tsumo ? -1 : loser;

    if (is_tsumo) {
        for (int i = 0; i < 4; i++) {
            if (i == winner) {
                sr.round_result.score_changes[i] = score.total_points;
            } else if (is_dealer_win) {
                int pay = score.ko_payment + honba_ * 100;
                sr.round_result.score_changes[i] = -pay;
            } else {
                int pay = (i == dealer()) ?
                    score.oya_payment + honba_ * 100 :
                    score.ko_payment + honba_ * 100;
                sr.round_result.score_changes[i] = -pay;
            }
        }
    } else {
        sr.round_result.losers.push_back(loser);
        sr.round_result.score_changes[winner] = score.total_points;
        sr.round_result.score_changes[loser] = -score.total_points;
    }

    // Apply scores
    for (int i = 0; i < 4; i++) {
        players_[i].score += sr.round_result.score_changes[i];
    }
    riichi_sticks_ = 0;

    // Dealer repeat?
    bool dealer_repeat = (winner == dealer());
    sr.round_result.dealer_repeat = dealer_repeat;

    advance_round(dealer_repeat);
    sr.game_over = check_game_end();
    if (sr.game_over) {
        phase_ = Phase::GAME_OVER;
    } else {
        start_round();
    }

    return sr;
}

StepResult Game::end_round_draw(const std::string& reason) {
    StepResult sr;
    sr.round_over = true;
    sr.round_result.is_draw = true;
    sr.round_result.draw_type = reason;

    if (reason == "荒牌流局") {
        // Tenpai payment
        int tenpai_count = 0;
        bool dealer_tenpai = false;
        for (int i = 0; i < 4; i++) {
            if (players_[i].hand.is_tenpai()) {
                tenpai_count += 1;
                if (i == dealer()) dealer_tenpai = true;
            }
        }

        if (tenpai_count > 0 && tenpai_count < 4) {
            int pay_total = 3000;
            int receive_each = pay_total / tenpai_count;
            int pay_each = pay_total / (4 - tenpai_count);
            for (int i = 0; i < 4; i++) {
                if (players_[i].hand.is_tenpai()) {
                    sr.round_result.score_changes[i] = receive_each;
                } else {
                    sr.round_result.score_changes[i] = -pay_each;
                }
            }
        }

        for (int i = 0; i < 4; i++) {
            players_[i].score += sr.round_result.score_changes[i];
        }

        sr.round_result.dealer_repeat = dealer_tenpai;
        advance_round(dealer_tenpai);
    } else {
        // Other draws: dealer repeat, keep honba
        sr.round_result.dealer_repeat = true;
        honba_ += 1;
    }

    sr.game_over = check_game_end();
    if (sr.game_over) {
        phase_ = Phase::GAME_OVER;
    } else {
        start_round();
    }

    return sr;
}

void Game::advance_round(bool dealer_repeat) {
    if (dealer_repeat) {
        honba_ += 1;
    } else {
        round_number_ += 1;
        if (round_number_ % 4 == 0) {
            round_wind_ += 1;
        }
        honba_ = 0;
    }
}

bool Game::check_game_end() const {
    // Hanchan: East + South = 8 rounds
    if (round_wind_ >= 2) {
        return true;
    }
    // Also end if any player is below 0
    for (int i = 0; i < 4; i++) {
        if (players_[i].score < 0) return true;
    }
    return false;
}

StepResult Game::make_step_result(bool round_over, bool game_over) {
    StepResult sr;
    sr.round_over = round_over;
    sr.game_over = game_over || (phase_ == Phase::GAME_OVER);
    return sr;
}

} // namespace mahjong
