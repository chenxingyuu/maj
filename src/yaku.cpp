#include "yaku.h"
#include <algorithm>
#include <set>

namespace mahjong {

void YakuEvaluation::add(const std::string& name, int han, bool yakuman) {
    yakus.push_back({name, han, yakuman});
    if (yakuman) {
        has_yakuman = true;
        yakuman_count += 1;
    }
    total_han += han;
}

// ---------- Wait type ----------

WaitType determine_wait_type(const WinDecomposition& dec, int wt) {
    for (auto& g : dec.groups) {
        if (g.type == WinGroup::Jantai && g.tile_type == wt) {
            return WaitType::Tanki;
        }
        if (g.type == WinGroup::Koutsu && g.tile_type == wt) {
            return WaitType::Shanpon;
        }
        if (g.type == WinGroup::Shuntsu) {
            int first = g.tile_type;
            if (wt == first + 1) return WaitType::Kanchan;
            if (wt == first && first % 9 == 6) return WaitType::Penchan;
            if (wt == first + 2 && first % 9 == 0) return WaitType::Penchan;
            if (wt == first || wt == first + 2) return WaitType::Ryanmen;
        }
    }
    return WaitType::Ryanmen;
}

// ---------- Helper functions ----------

static bool all_shuntsu(const WinDecomposition& dec) {
    for (auto& g : dec.groups) {
        if (g.type == WinGroup::Koutsu) return false;
    }
    return true;
}

static bool all_koutsu(const WinDecomposition& dec) {
    for (auto& g : dec.groups) {
        if (g.type == WinGroup::Shuntsu) return false;
    }
    return true;
}

static bool all_tiles_tanyao(const Hand& hand) {
    for (int i = 0; i < kNumTileTypes; i++) {
        if (hand.count(i) > 0 && is_yaochuuhai(i)) return false;
    }
    return true;
}

static bool meld_tiles_tanyao(const std::vector<Meld>& melds) {
    for (auto& m : melds) {
        for (int i = 0; i < m.tile_count; i++) {
            if (is_yaochuuhai(tile_type(m.tiles[i]))) return false;
        }
    }
    return true;
}

static int count_suit_types(const Hand& hand, const std::vector<Meld>& melds) {
    bool has_man = false, has_pin = false, has_sou = false, has_honor = false;
    for (int i = 0; i < kNumTileTypes; i++) {
        if (hand.count(i) > 0) {
            if (is_man(i)) has_man = true;
            if (is_pin(i)) has_pin = true;
            if (is_sou(i)) has_sou = true;
            if (is_honor(i)) has_honor = true;
        }
    }
    for (auto& m : melds) {
        for (int i = 0; i < m.tile_count; i++) {
            int t = tile_type(m.tiles[i]);
            if (is_man(t)) has_man = true;
            if (is_pin(t)) has_pin = true;
            if (is_sou(t)) has_sou = true;
            if (is_honor(t)) has_honor = true;
        }
    }
    int suits = (has_man ? 1 : 0) + (has_pin ? 1 : 0) + (has_sou ? 1 : 0);
    return suits + (has_honor ? 100 : 0);
}

static bool has_suit(const Hand& hand, const std::vector<Meld>& melds, int start, int end) {
    for (int i = start; i < end; i++) {
        if (hand.count(i) > 0) return true;
    }
    for (auto& m : melds) {
        for (int j = 0; j < m.tile_count; j++) {
            int t = tile_type(m.tiles[j]);
            if (t >= start && t < end) return true;
        }
    }
    return false;
}

static bool group_has_yaochuu(const WinGroup& g) {
    if (g.type == WinGroup::Koutsu || g.type == WinGroup::Jantai) {
        return is_yaochuuhai(g.tile_type);
    }
    return is_terminal(g.tile_type) || is_terminal(g.tile_type + 2);
}

static bool group_has_terminal(const WinGroup& g) {
    if (g.type == WinGroup::Koutsu || g.type == WinGroup::Jantai) {
        return is_terminal(g.tile_type);
    }
    return is_terminal(g.tile_type) || is_terminal(g.tile_type + 2);
}

static bool meld_has_yaochuu(const Meld& m) {
    for (int i = 0; i < m.tile_count; i++) {
        if (is_yaochuuhai(tile_type(m.tiles[i]))) return true;
    }
    return false;
}

static bool meld_has_terminal(const Meld& m) {
    for (int i = 0; i < m.tile_count; i++) {
        if (is_terminal(tile_type(m.tiles[i]))) return true;
    }
    return false;
}

static int count_ankou(const WinDecomposition& dec, const WinContext& ctx) {
    int cnt = 0;
    for (auto& g : dec.groups) {
        if (g.type != WinGroup::Koutsu) continue;
        bool is_open = false;
        for (auto& m : ctx.open_melds) {
            if (m.first_tile_type() == g.tile_type &&
                (m.type == MeldType::Pon || m.type == MeldType::Minkan)) {
                is_open = true;
                break;
            }
        }
        if (!is_open) {
            if (ctx.win_type == WinType::Ron && g.tile_type == ctx.win_tile) {
                // Ron on shanpon -> this koutsu is open
            } else {
                cnt += 1;
            }
        }
    }
    return cnt;
}

// ---------- Main yaku evaluation ----------

YakuEvaluation evaluate_yaku(const Hand& hand, const WinDecomposition& dec,
                             const WinContext& ctx) {
    YakuEvaluation result;
    int wt = ctx.win_tile;
    WaitType wait = determine_wait_type(dec, wt);
    bool menzen = ctx.is_menzen;

    // --- Yakuman ---

    // Tenhou
    if (ctx.is_tenhou) {
        result.add("天和", 13, true);
        return result;
    }
    // Chiihou
    if (ctx.is_chiihou) {
        result.add("地和", 13, true);
        return result;
    }

    // Suuankou
    int ankou = count_ankou(dec, ctx);
    if (ankou == 4) {
        if (wait == WaitType::Tanki) {
            result.add("四暗刻単騎", 26, true);
        } else {
            result.add("四暗刻", 13, true);
        }
    }

    // Daisangen
    {
        int dragon_koutsu = 0;
        for (auto& g : dec.groups) {
            if (g.type == WinGroup::Koutsu && is_dragon(g.tile_type)) dragon_koutsu += 1;
        }
        for (auto& m : ctx.open_melds) {
            int ft = m.first_tile_type();
            if (is_dragon(ft) && (m.type == MeldType::Pon || m.is_kan())) dragon_koutsu += 1;
        }
        if (dragon_koutsu >= 3) {
            result.add("大三元", 13, true);
        }
    }

    // Shousuushii / Daisuushii
    {
        int wind_koutsu = 0;
        int wind_jantai = 0;
        for (auto& g : dec.groups) {
            if (g.type == WinGroup::Koutsu && is_wind(g.tile_type)) wind_koutsu += 1;
            if (g.type == WinGroup::Jantai && is_wind(g.tile_type)) wind_jantai += 1;
        }
        for (auto& m : ctx.open_melds) {
            int ft = m.first_tile_type();
            if (is_wind(ft) && (m.type == MeldType::Pon || m.is_kan())) wind_koutsu += 1;
        }
        if (wind_koutsu == 4) {
            result.add("大四喜", 26, true);
        } else if (wind_koutsu == 3 && wind_jantai == 1) {
            result.add("小四喜", 13, true);
        }
    }

    // Tsuuiisou
    {
        bool all_honor = true;
        for (int i = 0; i < kNumTileTypes; i++) {
            if (hand.count(i) > 0 && !is_honor(i)) { all_honor = false; break; }
        }
        if (all_honor) {
            for (auto& m : ctx.open_melds) {
                for (int i = 0; i < m.tile_count; i++) {
                    if (!is_honor(tile_type(m.tiles[i]))) { all_honor = false; break; }
                }
                if (!all_honor) break;
            }
        }
        if (all_honor) result.add("字一色", 13, true);
    }

    // Chinroutou
    {
        bool all_term = true;
        for (int i = 0; i < kNumTileTypes; i++) {
            if (hand.count(i) > 0 && !is_terminal(i)) { all_term = false; break; }
        }
        if (all_term) {
            for (auto& m : ctx.open_melds) {
                for (int i = 0; i < m.tile_count; i++) {
                    if (!is_terminal(tile_type(m.tiles[i]))) { all_term = false; break; }
                }
                if (!all_term) break;
            }
        }
        if (all_term) result.add("清老頭", 13, true);
    }

    // Ryuuiisou
    {
        bool all_green = true;
        for (int i = 0; i < kNumTileTypes; i++) {
            if (hand.count(i) > 0 && !is_green_tile(i)) { all_green = false; break; }
        }
        if (all_green) {
            for (auto& m : ctx.open_melds) {
                for (int i = 0; i < m.tile_count; i++) {
                    if (!is_green_tile(tile_type(m.tiles[i]))) { all_green = false; break; }
                }
                if (!all_green) break;
            }
        }
        if (all_green) result.add("緑一色", 13, true);
    }

    // Chuurenpoutou (menzen only)
    if (menzen && ctx.open_melds.empty()) {
        for (int suit_start : {kManStart, kPinStart, kSouStart}) {
            bool one_suit = true;
            for (int i = 0; i < kNumTileTypes; i++) {
                if (hand.count(i) > 0 && (i < suit_start || i >= suit_start + 9)) {
                    one_suit = false;
                    break;
                }
            }
            if (!one_suit) continue;
            int pattern[] = {3,1,1,1,1,1,1,1,3};
            bool is_chuuren = true;
            int extra = -1;
            for (int i = 0; i < 9; i++) {
                int diff = hand.count(suit_start + i) - pattern[i];
                if (diff < 0) { is_chuuren = false; break; }
                if (diff == 1) extra = suit_start + i;
                else if (diff > 1) { is_chuuren = false; break; }
            }
            if (is_chuuren) {
                if (extra == wt) {
                    result.add("純正九蓮宝燈", 26, true);
                } else {
                    result.add("九蓮宝燈", 13, true);
                }
            }
        }
    }

    // Suukantsu
    {
        int kan_count = 0;
        for (auto& m : ctx.open_melds) {
            if (m.is_kan()) kan_count += 1;
        }
        for (auto& g : dec.groups) {
            (void)g;
        }
        if (kan_count == 4) result.add("四槓子", 13, true);
    }

    if (result.has_yakuman) return result;

    // --- Regular yaku ---

    // Riichi
    if (ctx.is_riichi && !ctx.is_double_riichi) {
        result.add("立直", 1);
    }
    if (ctx.is_double_riichi) {
        result.add("ダブル立直", 2);
    }

    // Ippatsu
    if (ctx.is_ippatsu) {
        result.add("一発", 1);
    }

    // Menzen Tsumo
    if (menzen && ctx.win_type == WinType::Tsumo) {
        result.add("門前清自摸和", 1);
    }

    // Pinfu (menzen, all shuntsu, non-yakuhai jantai, ryanmen wait)
    if (menzen && all_shuntsu(dec) && wait == WaitType::Ryanmen) {
        int jt = -1;
        for (auto& g : dec.groups) {
            if (g.type == WinGroup::Jantai) { jt = g.tile_type; break; }
        }
        bool yakuhai_head = (jt == ctx.round_wind + kWindStart) ||
                            (jt == ctx.seat_wind + kWindStart) ||
                            is_dragon(jt);
        if (!yakuhai_head) {
            result.add("平和", 1);
        }
    }

    // Tanyao
    if (all_tiles_tanyao(hand) && meld_tiles_tanyao(ctx.open_melds)) {
        result.add("断么九", 1);
    }

    // Iipeiko (menzen, two identical shuntsu)
    if (menzen) {
        int dup_count = 0;
        std::vector<int> shuntsu_types;
        for (auto& g : dec.groups) {
            if (g.type == WinGroup::Shuntsu) shuntsu_types.push_back(g.tile_type);
        }
        std::sort(shuntsu_types.begin(), shuntsu_types.end());
        for (size_t i = 1; i < shuntsu_types.size(); i++) {
            if (shuntsu_types[i] == shuntsu_types[i - 1]) dup_count += 1;
        }
        if (dup_count == 2) {
            result.add("二盃口", 3);
        } else if (dup_count == 1) {
            result.add("一盃口", 1);
        }
    }

    // Yakuhai (Dragons)
    for (auto& g : dec.groups) {
        if (g.type == WinGroup::Koutsu && is_dragon(g.tile_type)) {
            result.add("役牌:" + tile_type_to_string(g.tile_type), 1);
        }
    }
    for (auto& m : ctx.open_melds) {
        int ft = m.first_tile_type();
        if (is_dragon(ft) && (m.type == MeldType::Pon || m.is_kan())) {
            result.add("役牌:" + tile_type_to_string(ft), 1);
        }
    }

    // Yakuhai (Round wind)
    for (auto& g : dec.groups) {
        if (g.type == WinGroup::Koutsu && g.tile_type == ctx.round_wind + kWindStart) {
            result.add("場風:" + tile_type_to_string(g.tile_type), 1);
        }
    }
    for (auto& m : ctx.open_melds) {
        int ft = m.first_tile_type();
        if (ft == ctx.round_wind + kWindStart && (m.type == MeldType::Pon || m.is_kan())) {
            result.add("場風:" + tile_type_to_string(ft), 1);
        }
    }

    // Yakuhai (Seat wind)
    for (auto& g : dec.groups) {
        if (g.type == WinGroup::Koutsu && g.tile_type == ctx.seat_wind + kWindStart) {
            result.add("自風:" + tile_type_to_string(g.tile_type), 1);
        }
    }
    for (auto& m : ctx.open_melds) {
        int ft = m.first_tile_type();
        if (ft == ctx.seat_wind + kWindStart && (m.type == MeldType::Pon || m.is_kan())) {
            result.add("自風:" + tile_type_to_string(ft), 1);
        }
    }

    // Rinshan kaihou
    if (ctx.is_rinshan) {
        result.add("嶺上開花", 1);
    }
    // Chankan
    if (ctx.is_chankan) {
        result.add("搶槓", 1);
    }
    // Haitei
    if (ctx.is_haitei && ctx.win_type == WinType::Tsumo) {
        result.add("海底摸月", 1);
    }
    // Houtei
    if (ctx.is_houtei && ctx.win_type == WinType::Ron) {
        result.add("河底撈魚", 1);
    }

    // Toitoi
    if (all_koutsu(dec)) {
        result.add("対対和", 2);
    }

    // Sanankou
    if (ankou == 3) {
        result.add("三暗刻", 2);
    }

    // Sankantsu
    {
        int kans = 0;
        for (auto& m : ctx.open_melds) {
            if (m.is_kan()) kans += 1;
        }
        if (kans == 3) result.add("三槓子", 2);
    }

    // Shousangen
    {
        int dragon_k = 0;
        int dragon_j = 0;
        for (auto& g : dec.groups) {
            if (is_dragon(g.tile_type)) {
                if (g.type == WinGroup::Koutsu) dragon_k += 1;
                if (g.type == WinGroup::Jantai) dragon_j += 1;
            }
        }
        for (auto& m : ctx.open_melds) {
            int ft = m.first_tile_type();
            if (is_dragon(ft) && (m.type == MeldType::Pon || m.is_kan())) dragon_k += 1;
        }
        if (dragon_k == 2 && dragon_j == 1) {
            result.add("小三元", 2);
        }
    }

    // Honroutou
    {
        bool all_yaochuu = true;
        for (int i = 0; i < kNumTileTypes; i++) {
            if (hand.count(i) > 0 && !is_yaochuuhai(i)) { all_yaochuu = false; break; }
        }
        if (all_yaochuu) {
            for (auto& m : ctx.open_melds) {
                for (int i = 0; i < m.tile_count; i++) {
                    if (!is_yaochuuhai(tile_type(m.tiles[i]))) { all_yaochuu = false; break; }
                }
                if (!all_yaochuu) break;
            }
        }
        if (all_yaochuu) result.add("混老頭", 2);
    }

    // Chanta / Junchan
    {
        bool all_have_yaochuu = true;
        bool all_have_terminal = true;
        for (auto& g : dec.groups) {
            if (!group_has_yaochuu(g)) all_have_yaochuu = false;
            if (!group_has_terminal(g)) all_have_terminal = false;
        }
        for (auto& m : ctx.open_melds) {
            if (!meld_has_yaochuu(m)) all_have_yaochuu = false;
            if (!meld_has_terminal(m)) all_have_terminal = false;
        }
        bool has_honor_in_hand = false;
        for (int i = kWindStart; i < kNumTileTypes; i++) {
            if (hand.count(i) > 0) has_honor_in_hand = true;
        }

        if (all_have_terminal && !has_honor_in_hand) {
            result.add("純全帯么九", menzen ? 3 : 2);
        } else if (all_have_yaochuu && has_honor_in_hand) {
            result.add("混全帯么九", menzen ? 2 : 1);
        }
    }

    // Ittsu (straight 123-456-789 in one suit)
    {
        auto has_shuntsu = [&](int t) -> bool {
            for (auto& g : dec.groups) {
                if (g.type == WinGroup::Shuntsu && g.tile_type == t) return true;
            }
            for (auto& m : ctx.open_melds) {
                if (m.type == MeldType::Chi && m.first_tile_type() == t) return true;
            }
            return false;
        };
        for (int base : {kManStart, kPinStart, kSouStart}) {
            if (has_shuntsu(base) && has_shuntsu(base + 3) && has_shuntsu(base + 6)) {
                result.add("一気通貫", menzen ? 2 : 1);
                break;
            }
        }
    }

    // Sanshoku doujun
    {
        for (int n = 0; n <= 6; n++) {
            auto has_seq = [&](int base) -> bool {
                int t = base + n;
                for (auto& g : dec.groups) {
                    if (g.type == WinGroup::Shuntsu && g.tile_type == t) return true;
                }
                for (auto& m : ctx.open_melds) {
                    if (m.type == MeldType::Chi && m.first_tile_type() == t) return true;
                }
                return false;
            };
            if (has_seq(kManStart) && has_seq(kPinStart) && has_seq(kSouStart)) {
                result.add("三色同順", menzen ? 2 : 1);
                break;
            }
        }
    }

    // Sanshoku doukou
    {
        for (int n = 0; n < 9; n++) {
            auto has_kou = [&](int base) -> bool {
                int t = base + n;
                for (auto& g : dec.groups) {
                    if (g.type == WinGroup::Koutsu && g.tile_type == t) return true;
                }
                for (auto& m : ctx.open_melds) {
                    int ft = m.first_tile_type();
                    if (ft == t && (m.type == MeldType::Pon || m.is_kan())) return true;
                }
                return false;
            };
            if (has_kou(kManStart) && has_kou(kPinStart) && has_kou(kSouStart)) {
                result.add("三色同刻", 2);
                break;
            }
        }
    }

    // Honitsu / Chinitsu
    {
        bool has_honor = has_suit(hand, ctx.open_melds, kWindStart, kNumTileTypes);
        int num_suits = 0;
        int found_suit = -1;
        for (int s = 0; s < 3; s++) {
            int start = s * 9;
            if (has_suit(hand, ctx.open_melds, start, start + 9)) {
                num_suits += 1;
                found_suit = s;
            }
        }
        (void)found_suit;
        if (num_suits == 1 && !has_honor) {
            result.add("清一色", menzen ? 6 : 5);
        } else if (num_suits == 1 && has_honor) {
            result.add("混一色", menzen ? 3 : 2);
        }
    }

    return result;
}

// ---------- Chiitoitsu yaku ----------

YakuEvaluation evaluate_chiitoitsu_yaku(const Hand& hand, const WinContext& ctx) {
    YakuEvaluation result;
    result.add("七対子", 2);

    if (ctx.is_riichi && !ctx.is_double_riichi) result.add("立直", 1);
    if (ctx.is_double_riichi) result.add("ダブル立直", 2);
    if (ctx.is_ippatsu) result.add("一発", 1);
    if (ctx.win_type == WinType::Tsumo && ctx.is_menzen) result.add("門前清自摸和", 1);
    if (ctx.is_haitei && ctx.win_type == WinType::Tsumo) result.add("海底摸月", 1);
    if (ctx.is_houtei && ctx.win_type == WinType::Ron) result.add("河底撈魚", 1);

    if (all_tiles_tanyao(hand)) result.add("断么九", 1);

    bool has_honor = false;
    int num_suits = 0;
    for (int s = 0; s < 3; s++) {
        bool found = false;
        for (int i = s * 9; i < s * 9 + 9; i++) {
            if (hand.count(i) > 0) { found = true; break; }
        }
        if (found) num_suits += 1;
    }
    for (int i = kWindStart; i < kNumTileTypes; i++) {
        if (hand.count(i) > 0) { has_honor = true; break; }
    }
    if (num_suits == 1 && !has_honor) result.add("清一色", 6);
    else if (num_suits == 1 && has_honor) result.add("混一色", 3);

    bool all_yaochuu = true;
    for (int i = 0; i < kNumTileTypes; i++) {
        if (hand.count(i) > 0 && !is_yaochuuhai(i)) { all_yaochuu = false; break; }
    }
    if (all_yaochuu) result.add("混老頭", 2);

    return result;
}

// ---------- Kokushi yaku ----------

YakuEvaluation evaluate_kokushi_yaku(const Hand& hand, const WinContext& ctx) {
    YakuEvaluation result;
    bool is_13_wait = (hand.count(ctx.win_tile) == 2);
    if (is_13_wait) {
        result.add("国士無双十三面待ち", 26, true);
    } else {
        result.add("国士無双", 13, true);
    }
    return result;
}

// ---------- Find best yaku ----------

BestYakuResult find_best_yaku(const Hand& hand, const WinContext& ctx) {
    BestYakuResult best;
    best.eval.total_han = 0;

    // Try regular decompositions
    Hand full_hand = hand;
    auto decs = full_hand.decompose();

    for (auto& dec : decs) {
        auto eval = evaluate_yaku(hand, dec, ctx);
        if (eval.total_han > best.eval.total_han ||
            (eval.has_yakuman && !best.eval.has_yakuman)) {
            best.eval = eval;
            best.decomposition = dec;
            best.wait_type = determine_wait_type(dec, ctx.win_tile);
            best.is_chiitoitsu = false;
            best.is_kokushi = false;
        }
    }

    // Try chiitoitsu
    if (ctx.is_menzen) {
        int pairs = 0;
        int kinds = 0;
        for (int i = 0; i < kNumTileTypes; i++) {
            if (hand.count(i) == 2) { pairs += 1; kinds += 1; }
            else if (hand.count(i) > 0) kinds += 1;
        }
        if (pairs == 7) {
            auto eval = evaluate_chiitoitsu_yaku(hand, ctx);
            if (eval.total_han > best.eval.total_han) {
                best.eval = eval;
                best.is_chiitoitsu = true;
                best.is_kokushi = false;
                best.wait_type = WaitType::Tanki;
            }
        }
    }

    // Try kokushi
    if (ctx.is_menzen) {
        int unique = 0;
        bool has_pair = false;
        for (int i = 0; i < kNumYaochuu; i++) {
            int t = kYaochuuTypes[i];
            if (hand.count(t) >= 1) unique += 1;
            if (hand.count(t) >= 2) has_pair = true;
        }
        if (unique == 13 && has_pair && hand.total() == 14) {
            auto eval = evaluate_kokushi_yaku(hand, ctx);
            if (eval.has_yakuman) {
                best.eval = eval;
                best.is_kokushi = true;
                best.is_chiitoitsu = false;
            }
        }
    }

    return best;
}

} // namespace mahjong
