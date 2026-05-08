#include "yaku.h"
#include <algorithm>
#include <set>

// 具体役种判定逻辑的实现。
namespace mahjong {

// 添加一个役种到结果中。
// 役满数仅由实际命中的役满（yakuman_count）决定，不用总番数推算。
// 26 番役满（大四喜、四暗刻单骑等）按双倍役满计，13 番役满按单倍计；例如 大四喜+字一色+四暗刻单骑 = 2+1+2 = 五倍役满。
void YakuEvaluation::add(const std::string& name, int han, bool yakuman) {
    yakus.push_back({name, han, yakuman});
    if (yakuman) {
        has_yakuman = true;
        // double yakuman (han>=26) is counted as 2 yakuman units only when enabled.
        yakuman_count += (han >= 26) ? (allow_double_yakuman ? 2 : 1) : 1;
    }
    total_han += han;
}

// 根据役种枚举与可选牌种生成役名并追加。
void YakuEvaluation::add(Yaku y, int han, bool yakuman, int tile_type) {
    std::string name = yaku_name(y);
    if (tile_type >= 0 && (y == Yaku::Yakuhai || y == Yaku::RoundWind || y == Yaku::SeatWind))
        name += ":" + tile_type_to_string(tile_type);
    add(name, han, yakuman);
}

// 役种枚举 -> 显示用役名（役牌/場風/自風仅返回前缀，后缀由 add(Yaku, ..., tile_type) 追加）。
std::string yaku_name(Yaku y) {
    switch (y) {
        case Yaku::Tenhou: return "天和";
        case Yaku::Chiihou: return "地和";
        case Yaku::SuuankouTanki: return "四暗刻单骑";
        case Yaku::Suuankou: return "四暗刻";
        case Yaku::Daisangen: return "大三元";
        case Yaku::Daisuushii: return "大四喜";
        case Yaku::Shousuushii: return "小四喜";
        case Yaku::Tsuuiisou: return "字一色";
        case Yaku::Chinroutou: return "清老头";
        case Yaku::Ryuuiisou: return "绿一色";
        case Yaku::ChuurenJunsei: return "纯正九莲宝灯";
        case Yaku::ChuurenPoutou: return "九莲宝灯";
        case Yaku::Sukantsu: return "四杠子";
        case Yaku::Riichi: return "立直";
        case Yaku::DoubleRiichi: return "双立直";
        case Yaku::Ippatsu: return "一发";
        case Yaku::MenzenTsumo: return "门前清自摸和";
        case Yaku::Pinfu: return "平和";
        case Yaku::Tanyao: return "断么九";
        case Yaku::Ryanpeikou: return "二杯口";
        case Yaku::Iipeikou: return "一杯口";
        case Yaku::Yakuhai: return "役牌";
        case Yaku::RoundWind: return "场风";
        case Yaku::SeatWind: return "自风";
        case Yaku::RinshanKaihou: return "岭上开花";
        case Yaku::Chankan: return "抢杠";
        case Yaku::Haitei: return "海底摸月";
        case Yaku::Houtei: return "河底捞鱼";
        case Yaku::Toitoi: return "对对和";
        case Yaku::Sanankou: return "三暗刻";
        case Yaku::Sankantsu: return "三杠子";
        case Yaku::Shousangen: return "小三元";
        case Yaku::Honroutou: return "混老头";
        case Yaku::JunchanTanyao: return "纯全带么九";
        case Yaku::Chanta: return "混全带么九";
        case Yaku::Ikkitsuukan: return "一气通贯";
        case Yaku::SanshokuDoujun: return "三色同顺";
        case Yaku::SanshokuDoukou: return "三色同刻";
        case Yaku::Chinitsu: return "清一色";
        case Yaku::Honitsu: return "混一色";
        case Yaku::Chiitoitsu: return "七对子";
        case Yaku::Kokushi13: return "国士无双十三面";
        case Yaku::Kokushi: return "国士无双";
    }
    return "??";
}

// ---------- Wait type ----------

// 根据和牌分解确定听牌形态。
// dec: 和牌分解
// wt: 和牌所用的牌的牌种类（0..33）。
// 返回值：听牌形态。
WaitType determine_wait_type(const WinDecomposition& dec, int wt) {
    for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
        if (g.type == WinGroup::Jantai && g.tile_type == wt) { // 将牌听。
            return WaitType::Tanki; // 单骑听。
        }
        if (g.type == WinGroup::Koutsu && g.tile_type == wt) { // 刻子听。
            return WaitType::Shanpon; // 双碰听。
        }
        if (g.type == WinGroup::Shuntsu) {  // 顺子。
            int first = g.tile_type; // 顺子的第一张牌的牌种类（0..33）。
            if (wt == first + 1) return WaitType::Kanchan; // 嵌张听。
            if (wt == first && first % 9 == 6) return WaitType::Penchan; // 边张听。
            if (wt == first + 2 && first % 9 == 0) return WaitType::Penchan; // 边张听。
            if (wt == first || wt == first + 2) return WaitType::Ryanmen; // 两面听。
        }
    }
    return WaitType::Ryanmen; // 默认两面听。
}

// ---------- Helper functions ----------

// 是否所有面子都是顺子。
// dec: 和牌分解
// 返回值：是否所有面子都是顺子。
static bool all_shuntsu(const WinDecomposition& dec) {
    for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
        if (g.type == WinGroup::Koutsu) return false;
    }
    return true;
}

// 是否所有面子都是刻子。
// dec: 和牌分解
// 返回值：是否所有面子都是刻子。
static bool all_koutsu(const WinDecomposition& dec) {
    for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
        if (g.type == WinGroup::Shuntsu) return false;
    }
    return true;
}

// 是否所有牌都是么九牌。
// hand: 手牌
// 返回值：是否所有牌都是么九牌。
static bool all_tiles_tanyao(const Hand& hand) {
    for (int i = 0; i < kNumTileTypes; i++) { // 遍历所有牌种类。
        if (hand.count(i) > 0 && is_yaochuuhai(i)) return false; // 如果牌种类是么九牌，则返回 false。
    }
    return true;
}

// 是否所有副露的牌都是么九牌。
// melds: 副露
// 返回值：是否所有副露的牌都是么九牌。
static bool meld_tiles_tanyao(const std::vector<Meld>& melds) {
    for (auto& m : melds) {  // 遍历所有副露。
        for (int i = 0; i < m.tile_count; i++) { // 遍历副露中的所有牌。
            if (is_yaochuuhai(tile_type(m.tiles[i]))) return false; // 如果牌种类是么九牌，则返回 false。
        }
    }
    return true;
}

// 计算手牌中万、筒、索、字牌的种类数。
// hand: 手牌
// melds: 副露
// 返回值：手牌中万、筒、索、字牌的种类数。
static int count_suit_types(const Hand& hand, const std::vector<Meld>& melds) {
    bool has_man = false, has_pin = false, has_sou = false, has_honor = false; // 是否存在万、筒、索、字牌。
    for (int i = 0; i < kNumTileTypes; i++) { // 遍历所有牌种类。
        if (hand.count(i) > 0) { // 如果手牌中存在该牌种类，则设置相应的标志。
            if (is_man(i)) has_man = true; // 如果牌种类是万牌，则设置万牌标志。
            if (is_pin(i)) has_pin = true; // 如果牌种类是筒牌，则设置筒牌标志。
            if (is_sou(i)) has_sou = true; // 如果牌种类是索牌，则设置索牌标志。
            if (is_honor(i)) has_honor = true; // 如果牌种类是字牌，则设置字牌标志。
        }
    }
    for (auto& m : melds) { // 遍历所有副露。
        for (int i = 0; i < m.tile_count; i++) { // 遍历副露中的所有牌。
            int t = tile_type(m.tiles[i]); // 获取牌种类。
            if (is_man(t)) has_man = true; // 如果牌种类是万牌，则设置万牌标志。
            if (is_pin(t)) has_pin = true; // 如果牌种类是筒牌，则设置筒牌标志。
            if (is_sou(t)) has_sou = true; // 如果牌种类是索牌，则设置索牌标志。
            if (is_honor(t)) has_honor = true; // 如果牌种类是字牌，则设置字牌标志。
        }
    }
    int suits = (has_man ? 1 : 0) + (has_pin ? 1 : 0) + (has_sou ? 1 : 0); // 计算万、筒、索的种类数。
    return suits + (has_honor ? 100 : 0); // 返回万、筒、索、字牌的种类数。 
}

// 是否存在万、筒、索、字牌。
// hand: 手牌
// melds: 副露
// start: 起始牌种类
// end: 结束牌种类
// 返回值：是否存在万、筒、索、字牌。
static bool has_suit(const Hand& hand, const std::vector<Meld>& melds, int start, int end) {
    for (int i = start; i < end; i++) { // 遍历起始牌种类到结束牌种类的所有牌种类。
        if (hand.count(i) > 0) return true; // 如果手牌中存在该牌种类，则返回 true。
    }
    for (auto& m : melds) { // 遍历所有副露。
        for (int j = 0; j < m.tile_count; j++) { // 遍历副露中的所有牌。
            int t = tile_type(m.tiles[j]); // 获取牌种类。
            if (t >= start && t < end) return true; // 如果牌种类在起始牌种类到结束牌种类之间，则返回 true。
        }
    }
    return false;
}

// 是否存在幺九牌。
// g: 面子
// 返回值：是否存在幺九牌。
static bool group_has_yaochuu(const WinGroup& g) {
    if (g.type == WinGroup::Koutsu || g.type == WinGroup::Jantai) { // 如果面子是刻子或将牌，则判断是否存在幺九牌。
        return is_yaochuuhai(g.tile_type); // 如果牌种类是幺九牌，则返回 true。
    }
    return is_terminal(g.tile_type) || is_terminal(g.tile_type + 2); // 如果牌种类是么九牌，则返回 true。
}

// 是否存在边张。
// g: 面子
// 返回值：是否存在边张。
static bool group_has_terminal(const WinGroup& g) {
    if (g.type == WinGroup::Koutsu || g.type == WinGroup::Jantai) { // 如果面子是刻子或将牌，则判断是否存在边张。
        return is_terminal(g.tile_type); // 如果牌种类是边张，则返回 true。
    }
    return is_terminal(g.tile_type) || is_terminal(g.tile_type + 2); // 如果牌种类是边张，则返回 true。
}

// 是否存在幺九牌。
// m: 副露
// 返回值：是否存在幺九牌。
static bool meld_has_yaochuu(const Meld& m) {
    for (int i = 0; i < m.tile_count; i++) { // 遍历副露中的所有牌。
        if (is_yaochuuhai(tile_type(m.tiles[i]))) return true; // 如果牌种类是幺九牌，则返回 true。
    }
    return false;
}

// 是否存在边张。
// m: 副露
// 返回值：是否存在边张。
static bool meld_has_terminal(const Meld& m) {
    for (int i = 0; i < m.tile_count; i++) { // 遍历副露中的所有牌。
        if (is_terminal(tile_type(m.tiles[i]))) return true; // 如果牌种类是边张，则返回 true。
    }
    return false;
}

// 计算暗刻的数量。
// dec: 和牌分解
// ctx: 和牌时的上下文信息
// 返回值：暗刻的数量。
static int count_ankou(const WinDecomposition& dec, const WinContext& ctx) {
    int cnt = 0; // 暗刻的数量。
    for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
        if (g.type != WinGroup::Koutsu) continue; // 如果面子不是刻子，则跳过。
        bool is_open = false;  // 是否存在明刻。
        for (auto& m : ctx.open_melds) { // 遍历所有副露。
            if (m.first_tile_type() == g.tile_type && (m.type == MeldType::Pon || m.type == MeldType::Minkan)) { // 如果副露的第一个牌种类和面子相同，且副露的类型为碰或明杠，则设置为 true。
                is_open = true; // 如果副露的第一个牌种类和面子相同，且副露的类型为碰或明杠，则设置为 true。
                break; // 跳出循环。
            }
        } 
        if (!is_open) { // 如果副露的第一个牌种类和面子相同，且副露的类型为碰或明杠，则设置为 true。
            if (ctx.win_type == WinType::Ron && g.tile_type == ctx.win_tile) { // 如果和牌方式为荣和，且面子和和牌所用的牌相同，则跳过。
                // 荣和在双碰听的情况下，这个刻子是明刻。
                continue; // 跳过。
            } else {
                cnt += 1; // 暗刻的数量加 1。
            } 
        }
    }
    return cnt; // 返回暗刻的数量。
}

// ---------- Main yaku evaluation ----------

// 对一个具体的和牌分解（一般型）进行役种判定。
// hand: 手牌
// dec: 和牌分解
// ctx: 和牌时的上下文信息
// 返回值：役种判定结果。
YakuEvaluation evaluate_yaku(const Hand& hand, const WinDecomposition& dec,
                             const WinContext& ctx) {
    YakuEvaluation result; // 役种判定结果。
    int wt = ctx.win_tile; // 和牌所用的牌的牌种类（0..33）。
    WaitType wait = determine_wait_type(dec, wt); // 听牌形态。
    bool menzen = ctx.is_menzen; // 是否门前清。

    // --- Yakuman（天和/地和不提前 return，以便复合其他役满如大四喜+字一色+四暗刻单骑）---

    if (ctx.is_tenhou)
        result.add(Yaku::Tenhou, 13, true);
    if (ctx.is_chiihou)
        result.add(Yaku::Chiihou, 13, true);

    int ankou = count_ankou(dec, ctx);
    if (ankou == 4) {
        if (wait == WaitType::Tanki)
            result.add(Yaku::SuuankouTanki, 26, true);
        else
            result.add(Yaku::Suuankou, 13, true);
    }

    // Daisangen
    { // 大三元。
        int dragon_koutsu = 0; // 计算龙牌刻子的数量。
        for (auto& g : dec.groups) {
            if (g.type == WinGroup::Koutsu && is_dragon(g.tile_type)) dragon_koutsu += 1; // 如果面子是刻子，且牌种类是龙牌，则龙牌刻子的数量加 1。
        }
        for (auto& m : ctx.open_melds) { // 遍历所有副露。
            int ft = m.first_tile_type(); // 获取副露的第一个牌种类。
            if (is_dragon(ft) && (m.type == MeldType::Pon || m.is_kan())) dragon_koutsu += 1; // 如果副露的第一个牌种类是龙牌，且副露的类型为碰或明杠，则龙牌刻子的数量加 1。
        }
        if (dragon_koutsu >= 3)
            result.add(Yaku::Daisangen, 13, true);
    }

    // Shousuushii / Daisuushii
    { // 小四喜 / 大四喜。
        int wind_koutsu = 0; // 计算风牌刻子的数量。
        int wind_jantai = 0; // 计算风牌将牌的数量。
        for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
            if (g.type == WinGroup::Koutsu && is_wind(g.tile_type)) wind_koutsu += 1; // 如果面子是刻子，且牌种类是风牌，则风牌刻子的数量加 1。
            if (g.type == WinGroup::Jantai && is_wind(g.tile_type)) wind_jantai += 1; // 如果面子是将牌，且牌种类是风牌，则风牌将牌的数量加 1。
        }
        for (auto& m : ctx.open_melds) { // 遍历所有副露。
            int ft = m.first_tile_type(); // 获取副露的第一个牌种类。
            if (is_wind(ft) && (m.type == MeldType::Pon || m.is_kan())) wind_koutsu += 1; // 如果副露的第一个牌种类是风牌，且副露的类型为碰或明杠，则风牌刻子的数量加 1。
        }
        if (wind_koutsu == 4)
            result.add(Yaku::Daisuushii, 26, true);
        else if (wind_koutsu == 3 && wind_jantai == 1)
            result.add(Yaku::Shousuushii, 13, true);
    }

    // Tsuuiisou
    { // 字一色。
        bool all_honor = true; // 是否所有牌种类都是字牌。
        for (int i = 0; i < kNumTileTypes; i++) { // 遍历所有牌种类。
            if (hand.count(i) > 0 && !is_honor(i)) { all_honor = false; break; } // 如果手牌中存在该牌种类，且牌种类不是字牌，则设置为 false。
        }
        if (all_honor) { // 如果所有牌种类都是字牌，则判断是否存在明刻。
            for (auto& m : ctx.open_melds) { // 遍历所有副露。
                for (int i = 0; i < m.tile_count; i++) { // 遍历副露中的所有牌。
                    if (!is_honor(tile_type(m.tiles[i]))) { all_honor = false; break; } // 如果副露中的牌不是字牌，则设置为 false。
                }
                if (!all_honor) break; // 如果副露中的牌不是字牌，则跳出循环。
            }
        }
        if (all_honor) result.add(Yaku::Tsuuiisou, 13, true);
    }

    // Chinroutou
    {
        bool all_term = true; // 是否所有牌种类都是么九牌。
        for (int i = 0; i < kNumTileTypes; i++) {
            if (hand.count(i) > 0 && !is_terminal(i)) { all_term = false; break; } // 如果手牌中存在该牌种类，且牌种类不是么九牌，则设置为 false。
        }
        if (all_term) { // 如果所有牌种类都是么九牌，则判断是否存在明刻。
            for (auto& m : ctx.open_melds) { // 遍历所有副露。
                for (int i = 0; i < m.tile_count; i++) { // 遍历副露中的所有牌。
                    if (!is_terminal(tile_type(m.tiles[i]))) { all_term = false; break; } // 如果副露中的牌不是么九牌，则设置为 false。
                }
                if (!all_term) break; // 如果副露中的牌不是么九牌，则跳出循环。
            }
        }
        if (all_term) result.add(Yaku::Chinroutou, 13, true);
    }

    // Ryuuiisou
    {
        bool all_green = true; // 是否所有牌种类都是绿牌。
        for (int i = 0; i < kNumTileTypes; i++) {
            if (hand.count(i) > 0 && !is_green_tile(i)) { all_green = false; break; } // 如果手牌中存在该牌种类，且牌种类不是绿牌，则设置为 false。
        }
        if (all_green) {
            for (auto& m : ctx.open_melds) { // 遍历所有副露。
                for (int i = 0; i < m.tile_count; i++) { // 遍历副露中的所有牌。
                    if (!is_green_tile(tile_type(m.tiles[i]))) { all_green = false; break; } // 如果副露中的牌不是绿牌，则设置为 false。
                }
                if (!all_green) break; // 如果副露中的牌不是绿牌，则跳出循环。
            }
        }
        if (all_green) result.add(Yaku::Ryuuiisou, 13, true);
    }

    // Chuurenpoutou (menzen only) 纯正九莲宝灯（门前清）。
    if (menzen && ctx.open_melds.empty()) { // 是否门前清，且不存在副露。
        for (int suit_start : {kManStart, kPinStart, kSouStart}) { // 遍历万、筒、索的起始牌种类。
            bool one_suit = true; // 是否所有牌种类都是一种花色。
            for (int i = 0; i < kNumTileTypes; i++) { // 遍历所有牌种类。
                if (hand.count(i) > 0 && (i < suit_start || i >= suit_start + 9)) { // 如果手牌中存在该牌种类，且牌种类不在一种花色范围内，则设置为 false。
                    one_suit = false; // 如果手牌中存在该牌种类，且牌种类不在一种花色范围内，则设置为 false。
                    break; // 跳出循环。
                }
            }
            if (!one_suit) continue; // 如果所有牌种类都是一种花色，则跳过。
            int pattern[] = {3,1,1,1,1,1,1,1,3}; // 九莲宝灯的牌型。
            bool is_chuuren = true; // 是否是九莲宝灯。
            int extra = -1; // 额外牌。
            for (int i = 0; i < 9; i++) { // 遍历九莲宝灯的牌型。
                int diff = hand.count(suit_start + i) - pattern[i]; // 计算手牌中该牌种类的数量与九莲宝灯的牌型的数量之差。
                if (diff < 0) { is_chuuren = false; break; } // 如果手牌中该牌种类的数量小于九莲宝灯的牌型的数量，则设置为 false。
                if (diff == 1) extra = suit_start + i; // 如果手牌中该牌种类的数量等于九莲宝灯的牌型的数量，则设置为额外牌。
                else if (diff > 1) { is_chuuren = false; break; } // 如果手牌中该牌种类的数量大于九莲宝灯的牌型的数量，则设置为 false。
            }
            if (is_chuuren) { // 如果九莲宝灯，则判断是否是纯正九莲宝灯。
                if (extra == wt)
                    result.add(Yaku::ChuurenJunsei, 26, true);
                else
                    result.add(Yaku::ChuurenPoutou, 13, true);
            }
        }
    }

    // Suukantsu 四槓子。
    {
        int kan_count = 0; // 计算明杠的数量。
        for (auto& m : ctx.open_melds) { // 遍历所有副露。
            if (m.is_kan()) kan_count += 1; // 如果副露是明杠，则明杠的数量加 1。
        }
        if (kan_count == 4) result.add(Yaku::Sukantsu, 13, true);
    }

    if (result.has_yakuman) return result; // 如果包含任意役满，则返回役种判定结果。

    // --- Regular yaku ---

    if (ctx.is_riichi && !ctx.is_double_riichi)
        result.add(Yaku::Riichi, 1);
    if (ctx.is_double_riichi)
        result.add(Yaku::DoubleRiichi, 2);
    if (ctx.is_ippatsu)
        result.add(Yaku::Ippatsu, 1);
    if (menzen && ctx.win_type == WinType::Tsumo)
        result.add(Yaku::MenzenTsumo, 1);

    // Pinfu (menzen, all shuntsu, non-yakuhai jantai, ryanmen wait) 平和（门前清，全部顺子，非役牌将牌，两面听）。
    if (menzen && all_shuntsu(dec) && wait == WaitType::Ryanmen) {  
        int jt = -1; // 将牌的牌种类。
        for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
            if (g.type == WinGroup::Jantai) { jt = g.tile_type; break; } // 如果面子是将牌，则将将牌的牌种类设置为面子中第一张牌的牌种类。
        }
        bool yakuhai_head = (jt == ctx.round_wind + kWindStart) || (jt == ctx.seat_wind + kWindStart) || is_dragon(jt);  // 将牌是否为役牌将牌。
        if (!yakuhai_head)
            result.add(Yaku::Pinfu, 1);
    }
    if (all_tiles_tanyao(hand) && meld_tiles_tanyao(ctx.open_melds))
        result.add(Yaku::Tanyao, 1);

    // Iipeiko (menzen, two identical shuntsu) 二盃口（门前清，两个相同的顺子）。
    if (menzen) { // 是否门前清。
        int dup_count = 0; // 计算相同顺子的数量。
        std::vector<int> shuntsu_types; // 存储顺子的牌种类。
        for (auto& g : dec.groups) {  // 遍历和牌分解中的所有面子。
            if (g.type == WinGroup::Shuntsu) shuntsu_types.push_back(g.tile_type); // 如果面子是顺子，则将顺子的牌种类添加到存储顺子的牌种类的数组中。
        }
        std::sort(shuntsu_types.begin(), shuntsu_types.end()); // 对存储顺子的牌种类进行排序。
        for (size_t i = 1; i < shuntsu_types.size(); i++) { // 遍历存储顺子的牌种类的数组。
            if (shuntsu_types[i] == shuntsu_types[i - 1]) dup_count += 1; // 如果当前牌种类与前一个牌种类相同，则相同顺子的数量加 1。
        }
        if (dup_count == 2)
            result.add(Yaku::Ryanpeikou, 3);
        else if (dup_count == 1)
            result.add(Yaku::Iipeikou, 1);
    }

    // Yakuhai 役牌。
    for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
        if (g.type == WinGroup::Koutsu && is_dragon(g.tile_type)) // 如果面子是刻子，且牌种类是龙牌，则添加役牌。
            result.add(Yaku::Yakuhai, 1, false, g.tile_type);
    }
    for (auto& m : ctx.open_melds) { // 遍历所有副露。
        int ft = m.first_tile_type(); // 获取副露的第一个牌种类。
        if (is_dragon(ft) && (m.type == MeldType::Pon || m.is_kan())) // 如果副露的第一个牌种类是龙牌，且副露的类型为碰或明杠，则添加役牌。
            result.add(Yaku::Yakuhai, 1, false, ft);
    }
    // RoundWind 场风。
    for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
        if (g.type == WinGroup::Koutsu && g.tile_type == ctx.round_wind + kWindStart) // 如果面子是刻子，且牌种类是场风，则添加场风。
            result.add(Yaku::RoundWind, 1, false, g.tile_type);
    }
    for (auto& m : ctx.open_melds) { // 遍历所有副露。
        int ft = m.first_tile_type(); // 获取副露的第一个牌种类。
        if (ft == ctx.round_wind + kWindStart && (m.type == MeldType::Pon || m.is_kan())) // 如果副露的第一个牌种类是场风，且副露的类型为碰或明杠，则添加场风。
            result.add(Yaku::RoundWind, 1, false, ft);
    }
    // SeatWind 自风。
    for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
        if (g.type == WinGroup::Koutsu && g.tile_type == ctx.seat_wind + kWindStart)
            result.add(Yaku::SeatWind, 1, false, g.tile_type);
    }
    for (auto& m : ctx.open_melds) {
        int ft = m.first_tile_type();
        if (ft == ctx.seat_wind + kWindStart && (m.type == MeldType::Pon || m.is_kan()))
            result.add(Yaku::SeatWind, 1, false, ft);
    }

    // RinshanKaihou 岭上开花。
    if (ctx.is_rinshan) result.add(Yaku::RinshanKaihou, 1);
    // Chankan 抢杠。
    if (ctx.is_chankan) result.add(Yaku::Chankan, 1);
    // Haitei 海底摸月（仅自摸）。
    if (ctx.is_haitei && ctx.win_type == WinType::Tsumo) result.add(Yaku::Haitei, 1);
    // Houtei 河底捞鱼（仅荣和）。
    if (ctx.is_houtei && ctx.win_type == WinType::Ron) result.add(Yaku::Houtei, 1);

    // Toitoi 对对和。
    if (all_koutsu(dec)) result.add(Yaku::Toitoi, 2);
    // Sanankou 三暗刻。
    if (ankou == 3) result.add(Yaku::Sanankou, 2);

    // Sankantsu 三杠子。
    {
        int kans = 0; // 计算明杠的数量。
        for (auto& m : ctx.open_melds) {
            if (m.is_kan()) kans += 1; // 如果副露是明杠，则明杠的数量加 1。
        }
        if (kans == 3) result.add(Yaku::Sankantsu, 2); // 如果明杠的数量等于 3，则三槓子。
    }

    // Shousangen 小三元。
    {
        int dragon_k = 0; // 计算龙牌刻子的数量。
        int dragon_j = 0; // 计算龙牌将牌的数量。
        for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
            if (is_dragon(g.tile_type)) { // 如果面子是龙牌，则判断是龙牌刻子还是龙牌将牌。
                if (g.type == WinGroup::Koutsu) dragon_k += 1; // 如果面子是刻子，且牌种类是龙牌，则龙牌刻子的数量加 1。
                if (g.type == WinGroup::Jantai) dragon_j += 1; // 如果面子是将牌，且牌种类是龙牌，则龙牌将牌的数量加 1。
            }
        }
        for (auto& m : ctx.open_melds) { // 遍历所有副露。
            int ft = m.first_tile_type(); // 获取副露的第一个牌种类。
            if (is_dragon(ft) && (m.type == MeldType::Pon || m.is_kan())) dragon_k += 1; // 如果副露的第一个牌种类是龙牌，且副露的类型为碰或明杠，则龙牌刻子的数量加 1。
        }
        if (dragon_k == 2 && dragon_j == 1)
            result.add(Yaku::Shousangen, 2);
    }

    // Honroutou 混老头。   
    {
        bool all_yaochuu = true; // 是否所有手牌都是幺九牌。
        for (int i = 0; i < kNumTileTypes; i++) { // 遍历所有牌种类。
            if (hand.count(i) > 0 && !is_yaochuuhai(i)) { all_yaochuu = false; break; } // 如果手牌中存在该牌种类，且该牌种类不是幺九牌，则设置为 false。
        }
        if (all_yaochuu) result.add(Yaku::Honroutou, 2);
    }

    // Chanta / Junchan 混全带么九 / 纯全带么九。   
    {
        bool all_have_yaochuu = true; // 是否所有手牌都是幺九牌。
        bool all_have_terminal = true; // 是否所有手牌都是边张。
        for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
            if (!group_has_yaochuu(g)) all_have_yaochuu = false; // 如果面子不是幺九牌，则设置为 false。
            if (!group_has_terminal(g)) all_have_terminal = false; // 如果面子不是边张，则设置为 false。
        }
        for (auto& m : ctx.open_melds) { // 遍历所有副露。
            if (!meld_has_yaochuu(m)) all_have_yaochuu = false; // 如果副露不是幺九牌，则设置为 false。
            if (!meld_has_terminal(m)) all_have_terminal = false; // 如果副露不是边张，则设置为 false。
        }
        bool has_honor_in_hand = false; // 是否手牌中有字牌。
        for (int i = kWindStart; i < kNumTileTypes; i++) {
            if (hand.count(i) > 0) has_honor_in_hand = true; // 如果手牌中存在该牌种类，则设置为 true。
        }

        if (all_have_terminal && !has_honor_in_hand) // 是否所有手牌都是边张，且手牌中没有字牌。
            result.add(Yaku::JunchanTanyao, menzen ? 3 : 2);
        else if (all_have_yaochuu && has_honor_in_hand) // 是否所有手牌都是幺九牌，且手牌中有字牌。
            result.add(Yaku::Chanta, menzen ? 2 : 1); 
    }

    // Ittsu (straight 123-456-789 in one suit) 一气通贯。
    {
        auto has_shuntsu = [&](int t) -> bool { // 是否存在顺子。
            for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
                if (g.type == WinGroup::Shuntsu && g.tile_type == t) return true; // 如果面子是顺子，且牌种类是 t，则返回 true。
            }
            for (auto& m : ctx.open_melds) {
                if (m.type == MeldType::Chi && m.first_tile_type() == t) return true; // 如果副露是吃，且第一个牌种类是 t，则返回 true。
            }
            return false; // 如果不存在顺子，则返回 false。
        };
        for (int base : {kManStart, kPinStart, kSouStart}) { // 遍历万、筒、索。
            if (has_shuntsu(base) && has_shuntsu(base + 3) && has_shuntsu(base + 6)) {
                result.add(Yaku::Ikkitsuukan, menzen ? 2 : 1);
                break;
            }
        }
    }

    // Sanshoku doujun 三色同顺。
    {
        for (int n = 0; n <= 6; n++) { // 遍历万、筒、索。
            auto has_seq = [&](int base) -> bool { // 是否存在顺子。    
                int t = base + n;
                for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
                    if (g.type == WinGroup::Shuntsu && g.tile_type == t) return true; // 如果面子是顺子，且牌种类是 t，则返回 true。
                }
                for (auto& m : ctx.open_melds) { // 遍历所有副露。
                    if (m.type == MeldType::Chi && m.first_tile_type() == t) return true; // 如果副露是吃，且第一个牌种类是 t，则返回 true。
                }
                return false; // 如果不存在顺子，则返回 false。
            };
            if (has_seq(kManStart) && has_seq(kPinStart) && has_seq(kSouStart)) {
                result.add(Yaku::SanshokuDoujun, menzen ? 2 : 1);
                break;
            }
        }
    }

    // Sanshoku doukou 三色同刻。
    {
        for (int n = 0; n < 9; n++) { // 遍历万、筒、索。
            auto has_kou = [&](int base) -> bool {
                int t = base + n;
                for (auto& g : dec.groups) { // 遍历和牌分解中的所有面子。
                    if (g.type == WinGroup::Koutsu && g.tile_type == t) return true; // 如果面子是刻子，且牌种类是 t，则返回 true。
                }
                for (auto& m : ctx.open_melds) { // 遍历所有副露。
                    int ft = m.first_tile_type(); // 获取副露的第一个牌种类。
                    if (ft == t && (m.type == MeldType::Pon || m.is_kan())) return true; // 如果副露的第一个牌种类是 t，且副露的类型为碰或明杠，则返回 true。
                }
                return false; // 如果不存在刻子，则返回 false。
            };
            if (has_kou(kManStart) && has_kou(kPinStart) && has_kou(kSouStart)) {
                result.add(Yaku::SanshokuDoukou, 2);
                break;
            }
        }
    }

    // Honitsu / Chinitsu 混一色 / 清一色。
    {
        bool has_honor = has_suit(hand, ctx.open_melds, kWindStart, kNumTileTypes); // 是否存在字牌。
        int num_suits = 0; // 牌种类的数量。
        int found_suit = -1; // 找到的牌种类。
        for (int s = 0; s < 3; s++) { // 遍历万、筒、索。
            int start = s * 9; // 起始牌种类。
            if (has_suit(hand, ctx.open_melds, start, start + 9)) {
                num_suits += 1; // 牌种类的数量加 1。
                found_suit = s;
            }
        }
        (void)found_suit; // 忽略找到的牌种类。
        if (num_suits == 1 && !has_honor)
            result.add(Yaku::Chinitsu, menzen ? 6 : 5);
        else if (num_suits == 1 && has_honor)
            result.add(Yaku::Honitsu, menzen ? 3 : 2);
    }

    return result;
}

// ---------- Chiitoitsu yaku 七対子 ----------

YakuEvaluation evaluate_chiitoitsu_yaku(const Hand& hand, const WinContext& ctx) {
    YakuEvaluation result; // 役种判定结果。
    result.add(Yaku::Chiitoitsu, 2);

    if (ctx.is_riichi && !ctx.is_double_riichi) result.add(Yaku::Riichi, 1); // 立直。
    if (ctx.is_double_riichi) result.add(Yaku::DoubleRiichi, 2); // 两立直。
    if (ctx.is_ippatsu) result.add(Yaku::Ippatsu, 1);
    if (ctx.win_type == WinType::Tsumo && ctx.is_menzen) result.add(Yaku::MenzenTsumo, 1); // 门前清自摸和。
    // Haitei 海底摸月（仅自摸）。
    if (ctx.is_haitei && ctx.win_type == WinType::Tsumo) result.add(Yaku::Haitei, 1);
    // Houtei 河底捞鱼（仅荣和）。
    if (ctx.is_houtei && ctx.win_type == WinType::Ron) result.add(Yaku::Houtei, 1);

    if (all_tiles_tanyao(hand)) result.add(Yaku::Tanyao, 1); // 断么九。

    bool has_honor = false; // 是否存在字牌。
    int num_suits = 0; // 牌种类的数量。
    for (int s = 0; s < 3; s++) {
        bool found = false; // 是否找到牌种类。
        for (int i = s * 9; i < s * 9 + 9; i++) { // 遍历万、筒、索。
            if (hand.count(i) > 0) { found = true; break; } // 如果手牌中存在该牌种类，则设置为 true。
        }
        if (found) num_suits += 1; // 牌种类的数量加 1。
    }
    for (int i = kWindStart; i < kNumTileTypes; i++) { // 遍历字牌。
        if (hand.count(i) > 0) { has_honor = true; break; } // 如果手牌中存在该牌种类，则设置为 true。
    }
    if (num_suits == 1 && !has_honor) result.add(Yaku::Chinitsu, 6);
    else if (num_suits == 1 && has_honor) result.add(Yaku::Honitsu, 3);

    bool all_yaochuu = true; // 是否所有手牌都是幺九牌。
    for (int i = 0; i < kNumTileTypes; i++) {
        if (hand.count(i) > 0 && !is_yaochuuhai(i)) { all_yaochuu = false; break; } // 如果手牌中存在该牌种类，且该牌种类不是幺九牌，则设置为 false。
    }
    if (all_yaochuu) result.add(Yaku::Honroutou, 2);

    return result;
}

// ---------- Kokushi yaku 国士无双 ----------

YakuEvaluation evaluate_kokushi_yaku(const Hand& hand, const WinContext& ctx) {
    YakuEvaluation result; // 役种判定结果。
    bool is_13_wait = (hand.count(ctx.win_tile) == 2); // 是否国士无双十三面听。
    if (is_13_wait) {
        result.add(Yaku::Kokushi13, 26, true);
    } else {
        result.add(Yaku::Kokushi, 13, true);
    }
    return result;
}

// ---------- Find best yaku 选择最佳役种 ----------

BestYakuResult find_best_yaku(const Hand& hand, const WinContext& ctx) {
    return find_best_yaku(hand, ctx, /*open_melds=*/0);
}

BestYakuResult find_best_yaku(const Hand& hand, const WinContext& ctx, int open_melds) {
    BestYakuResult best;
    best.eval.total_han = 0;

    // 一般型分解（带副露感知）。
    Hand full_hand = hand;
    auto decs = full_hand.decompose(open_melds);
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

    // 七对子 / 国士无双形态仅在闭手 14 张（无副露）时成立。
    if (open_melds > 0) return best;

    // Try chiitoitsu
    if (ctx.is_menzen) { // 是否门前清。
        int pairs = 0; // 对子的数量。
        int kinds = 0; // 牌种类的数量。
        for (int i = 0; i < kNumTileTypes; i++) {
            if (hand.count(i) == 2) { pairs += 1; kinds += 1; } // 如果手牌中存在该牌种类，且该牌种类为对子，则对子的数量加 1。
            else if (hand.count(i) > 0) kinds += 1; // 如果手牌中存在该牌种类，则牌种类的数量加 1。
        }
        if (pairs == 7) { // 如果对子的数量等于 7，则七对子。
            auto eval = evaluate_chiitoitsu_yaku(hand, ctx);
            if (eval.total_han > best.eval.total_han) { // 如果七对子的番数大于最佳役种的番数，则更新最佳役种。
                best.eval = eval; // 更新最佳役种。
                best.is_chiitoitsu = true; // 是否为七对子形态。
                best.is_kokushi = false; // 是否为国士无双形态。
                best.wait_type = WaitType::Tanki; // 听牌形态。
            }
        }
    }

    // Try kokushi
    if (ctx.is_menzen) { // 是否门前清。
        int unique = 0; // 牌种类的数量。
        bool has_pair = false; // 是否存在对子。
        for (int i = 0; i < kNumYaochuu; i++) { // 遍历所有幺九牌。
            int t = kYaochuuTypes[i];
            if (hand.count(t) >= 1) unique += 1; // 如果手牌中存在该牌种类，则牌种类的数量加 1。
            if (hand.count(t) >= 2) has_pair = true; // 如果手牌中存在该牌种类，且该牌种类为对子，则设置为 true。
        }
        if (unique == 13 && has_pair && hand.total() == 14) { // 如果牌种类的数量等于 13，且存在对子，且手牌总张数等于 14，则国士无双。
            auto eval = evaluate_kokushi_yaku(hand, ctx); // 评估国士无双的役种。
            if (eval.has_yakuman) { // 如果国士无双的役种包含役满，则更新最佳役种。
                best.eval = eval; // 更新最佳役种。
                best.is_kokushi = true; // 是否为国士无双形态。
                best.is_chiitoitsu = false; // 是否为七对子形态。
            }
        }
    }

    return best;
}

} // namespace mahjong
