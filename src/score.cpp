#include "score.h"
#include <algorithm>

namespace mahjong {

// 将点数向上取整到最近的 100 点。
int round_up_100(int p) {
    return ((p + 99) / 100) * 100;
}

// 符数计算：
// - 底符：自摸/门清荣和/副露荣和的基础符
// - 面子符：刻子/杠子，根据幺九/中张、明/暗不同有不同加符
// - 将牌符：役牌将、场风/自风将等
// - 听牌符：嵌张/边张/单骑听额外加符
// - 自摸符：自摸额外 +2 符
int calculate_fu(const Hand& hand, const WinDecomposition& dec,
                 const WinContext& ctx, WaitType wait) {
    int fu = 0;

    // Base fu
    if (ctx.win_type == WinType::Ron && ctx.is_menzen) {
        fu = 30;
    } else if (ctx.win_type == WinType::Tsumo) {
        fu = 20;
    } else {
        fu = 30;
    }

    // Mentsu fu
    for (auto& g : dec.groups) {
        if (g.type == WinGroup::Shuntsu || g.type == WinGroup::Jantai) continue;
        if (g.type == WinGroup::Koutsu) {
            bool is_open_kou = false;
            for (auto& m : ctx.open_melds) {
                if (m.first_tile_type() == g.tile_type && m.type == MeldType::Pon) {
                    is_open_kou = true;
                    break;
                }
            }
            int base = is_yaochuuhai(g.tile_type) ? 8 : 4;
            if (is_open_kou) base /= 2;
            fu += base;
        }
    }

    // Kan fu from open melds
    for (auto& m : ctx.open_melds) {
        if (!m.is_kan()) continue;
        int ft = m.first_tile_type();
        int base = is_yaochuuhai(ft) ? 32 : 16;
        if (m.type == MeldType::Minkan || m.type == MeldType::Kakan) base /= 2;
        fu += base;
    }

    // Jantai fu
    for (auto& g : dec.groups) {
        if (g.type != WinGroup::Jantai) continue;
        if (is_dragon(g.tile_type)) fu += 2;
        if (g.tile_type == ctx.round_wind + kWindStart) fu += 2;
        if (g.tile_type == ctx.seat_wind + kWindStart) fu += 2;
    }

    // Wait fu
    if (wait == WaitType::Kanchan || wait == WaitType::Penchan || wait == WaitType::Tanki) {
        fu += 2;
    }

    // Tsumo fu
    if (ctx.win_type == WinType::Tsumo) {
        fu += 2;
    }

    // Round up to next 10
    fu = ((fu + 9) / 10) * 10;

    // Special: pinfu tsumo = 20fu, pinfu ron = 30fu
    // Open hand with no fu except base = minimum 30
    if (fu < 30 && !ctx.is_menzen) fu = 30;

    return fu;
}

// 根据番数与符数计算基本点，并套用满贯/跳满/倍满/三倍满/役满等上限。
int calculate_base_points(int han, int fu) {
    if (han >= 78) return 8000 * 6;  // 6x yakuman
    if (han >= 65) return 8000 * 5;
    if (han >= 52) return 8000 * 4;
    if (han >= 39) return 8000 * 3;
    if (han >= 26) return 8000 * 2;  // double yakuman
    if (han >= 13) return 8000;       // yakuman
    if (han >= 11) return 6000;       // sanbaiman
    if (han >= 8)  return 4000;       // baiman
    if (han >= 6)  return 3000;       // haneman
    if (han >= 5)  return 2000;       // mangan

    int base = fu * (1 << (han + 2));
    if (base >= 2000) return 2000;    // mangan
    return base;
}

static std::string get_limit_name(int han, int fu) {
    if (han >= 13) return "役満";
    if (han >= 11) return "三倍満";
    if (han >= 8)  return "倍満";
    if (han >= 6)  return "跳満";
    int base = fu * (1 << (han + 2));
    if (han >= 5 || base >= 2000) return "満貫";
    return "";
}

// 结合番、符、庄家与否、本场数与立直棒，计算点棒收支。
ScoreResult calculate_score(const BestYakuResult& yaku_result,
                            const WinContext& ctx,
                            bool is_dealer,
                            int honba, int riichi_sticks) {
    // 向后兼容：默认规则参数。
    return calculate_score(yaku_result, ctx, is_dealer, honba, riichi_sticks, RuleConfig{});
}

ScoreResult calculate_score(const BestYakuResult& yaku_result,
                            const WinContext& ctx,
                            bool is_dealer,
                            int honba, int riichi_sticks,
                            const RuleConfig& config) {
    ScoreResult sr;
    sr.han = yaku_result.eval.total_han;

    // 根据规则允许策略调整“役满个数”：
    // - double yakuman：通常由 han>=26 这种类别编码为 2 个役满单位
    // - multiple yakuman：可选择是否将多个役满单位封顶为 1
    int yakuman_cnt = 0;
    for (const auto& yr : yaku_result.eval.yakus) {
        if (!yr.is_yakuman) continue;
        if (yr.han >= 26) {
            yakuman_cnt += config.allow_double_yakuman ? 2 : 1;
        } else {
            yakuman_cnt += 1;
        }
    }
    if (!config.allow_multiple_yakuman && yakuman_cnt > 0) {
        yakuman_cnt = 1;
    }

    sr.is_yakuman = yakuman_cnt > 0;
    sr.yakuman_count = yakuman_cnt;

    // 役满点数只按实际役满个数（yakuman_count）计，不按番数推算；例如 31 番（平和+30 宝牌）仍按普通满贯/倍满等计。
    if (sr.is_yakuman) {
        sr.fu = 0;
        sr.base_points = 8000 * sr.yakuman_count;
    } else if (yaku_result.is_chiitoitsu) {
        sr.fu = 25;
        sr.base_points = calculate_base_points(sr.han, sr.fu);
    } else {
        sr.fu = calculate_fu(yaku_result.eval.yakus.empty() ?
                             Hand() : Hand(), // placeholder
                             yaku_result.decomposition, ctx, yaku_result.wait_type);

        // 平和特判：calculate_fu 算出来的 pinfu tsumo = 20(底符) +2(自摸) =22 → 进位 30，
        // 这是错误的。日麻规则规定平和自摸固定 20 符（不计自摸符），平和荣和固定 30 符（门清荣
        // 和底符 30，无其它加符）。这里在 yakus 列表里发现 Pinfu 后就覆写。
        bool has_pinfu = false;
        for (const auto& yr : yaku_result.eval.yakus) {
            if (yr.name == yaku_name(Yaku::Pinfu)) { has_pinfu = true; break; }
        }
        if (has_pinfu) {
            sr.fu = (ctx.win_type == WinType::Tsumo) ? 20 : 30;
        }

        sr.base_points = calculate_base_points(sr.han, sr.fu);
    }

    sr.limit_name = sr.is_yakuman ? "役満" : get_limit_name(sr.han, sr.fu);

    int honba_bonus = honba * config.honba_bonus;
    int riichi_bonus = riichi_sticks * config.riichi_deposit;

    if (is_dealer) {
        if (ctx.win_type == WinType::Tsumo) {
            sr.ko_payment = round_up_100(sr.base_points * 2);
            sr.oya_payment = 0;
            sr.total_points = sr.ko_payment * 3 + honba_bonus + riichi_bonus;
        } else {
            sr.total_points = round_up_100(sr.base_points * 6) + honba_bonus + riichi_bonus;
            sr.ko_payment = 0;
            sr.oya_payment = 0;
        }
    } else {
        if (ctx.win_type == WinType::Tsumo) {
            sr.ko_payment = round_up_100(sr.base_points);
            sr.oya_payment = round_up_100(sr.base_points * 2);
            sr.total_points = sr.ko_payment * 2 + sr.oya_payment + honba_bonus + riichi_bonus;
        } else {
            sr.total_points = round_up_100(sr.base_points * 4) + honba_bonus + riichi_bonus;
            sr.ko_payment = 0;
            sr.oya_payment = 0;
        }
    }

    return sr;
}

} // namespace mahjong
