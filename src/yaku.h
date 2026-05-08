#pragma once
#include "hand.h"
#include "meld.h"
#include "tile.h"
#include "rule_config.h"
#include <vector>
#include <string>

// 役种判定与番数统计（Yaku evaluation）。
namespace mahjong {

// 役种枚举，避免在逻辑中硬编码役名字符串。
// 带牌种参数的役（役牌/場風/自風）通过 add_yaku(result, Yaku, han, yakuman, tile_type) 追加。
enum class Yaku {
    Tenhou, Chiihou, // 天和 / 地和。
    SuuankouTanki, Suuankou, // 四暗刻单骑 / 四暗刻。
    Daisangen, Daisuushii, Shousuushii, // 大三元 / 大四喜 / 小四喜。
    Tsuuiisou, Chinroutou, Ryuuiisou, // 字一色 / 清老头 / 绿一色。
    ChuurenJunsei, ChuurenPoutou, Sukantsu, // 纯正九莲宝灯 / 九莲宝灯 / 四杠子。
    Riichi, DoubleRiichi, Ippatsu, MenzenTsumo, // 立直 / 两立直 / 一发 / 门前清自摸和。
    Pinfu, Tanyao, Ryanpeikou, Iipeikou, // 平和 / 断么九 / 二杯口 / 一杯口。
    Yakuhai, RoundWind, SeatWind, // 役牌 / 场风 / 自风。
    RinshanKaihou, Chankan, Haitei, Houtei, // 岭上开花 / 抢杠 / 海底摸月 / 河底捞鱼。
    Toitoi, Sanankou, Sankantsu, Shousangen, Honroutou, // 对对和 / 三暗刻 / 三杠子 / 小三元 / 混老头。
    JunchanTanyao, Chanta, Ikkitsuukan, SanshokuDoujun, SanshokuDoukou, // 纯全带么九 / 混全带么九 / 一气通贯 / 三色同顺 / 三色同刻。
    Chinitsu, Honitsu, Chiitoitsu, Kokushi13, Kokushi, // 清一色 / 混一色 / 七对子 / 国士无双十三面 / 国士无双。
};

// 将役种枚举转为显示用役名（不含牌种后缀）。
std::string yaku_name(Yaku y);

// 单个役种的判定结果。
struct YakuResult {
    // 役名（英文字符串）。
    std::string name;
    // 役的番数（役满按 13 番或特定约定计数）。
    int han;
    // 是否为役满（true 表示本役为役满）。
    bool is_yakuman = false;
};

// 和牌方式：自摸 / 荣和。
enum class WinType { Tsumo, Ron };
// 听牌形态：
// - Ryanmen : 两面听（如 34 听 2/5）
// - Shanpon : 双碰听（两个刻子缺一张）
// - Kanchan : 嵌张听（如 35 听 4）
// - Penchan : 边张听（如 12 听 3 或 89 听 7）
// - Tanki   : 单骑听（将牌单张听）
enum class WaitType { Ryanmen, Shanpon, Kanchan, Penchan, Tanki };

// 和牌时的上下文信息，用于役种判定。
struct WinContext {
    // 和牌方式：自摸 / 荣和。
    WinType win_type = WinType::Tsumo;
    // 和牌所用的牌的牌种类（0..33）。
    int win_tile = -1;       // tile_type of winning tile
    // 场风：0=东，1=南（本引擎只实现东南战）。
    int round_wind = 0;      // 0=East
    // 自风：0=东,1=南,2=西,3=北。
    int seat_wind = 0;
    // 是否门前清（无明副露）。
    bool is_menzen = true;
    // 立直状态。
    bool is_riichi = false;
    bool is_double_riichi = false;
    bool is_ippatsu = false;    
    // 岭上开花 / 枪杠 / 海底捞月 / 河底捞鱼。
    bool is_rinshan = false;
    bool is_chankan = false;
    bool is_haitei = false;
    bool is_houtei = false;
    // 天和 / 地和。
    bool is_tenhou = false;
    bool is_chiihou = false;
    // 是否为起手一巡内（用于天和/地和判定的辅助）。
    bool is_first_turn = false;

    // 已经公开的副露（吃/碰/杠），仅包含明副露。
    std::vector<Meld> open_melds;
};

WaitType determine_wait_type(const WinDecomposition& dec, int win_tile_type);

struct YakuEvaluation {
    // 命中的役种列表。
    std::vector<YakuResult> yakus;
    // 总番数（役满也计入番数中）。
    int total_han = 0;
    // 是否包含任意役满。
    bool has_yakuman = false;
    // 役满的个数（复合役满时大于 1）。
    int yakuman_count = 0;

    // 是否允许“双倍役满”。当为 false 时，han >= 26 的役满按 1 个役满计。
    bool allow_double_yakuman = true;

    void add(const std::string& name, int han, bool yakuman = false);
    // 通过役种枚举追加，tile_type >= 0 时用于役牌/場風/自風的牌种后缀。
    void add(Yaku y, int han, bool yakuman = false, int tile_type = -1);
};

// 对一个具体的和牌分解（一般型）进行役种判定。
YakuEvaluation evaluate_yaku(const Hand& hand, const WinDecomposition& dec,
                             const WinContext& ctx);

YakuEvaluation evaluate_yaku(const Hand& hand, const WinDecomposition& dec,
                             const WinContext& ctx, const RuleConfig& config);

// 七对子形态的役种判定。
YakuEvaluation evaluate_chiitoitsu_yaku(const Hand& hand, const WinContext& ctx);
YakuEvaluation evaluate_chiitoitsu_yaku(const Hand& hand, const WinContext& ctx, const RuleConfig& config);
// 国士无双形态的役种判定。
YakuEvaluation evaluate_kokushi_yaku(const Hand& hand, const WinContext& ctx);
YakuEvaluation evaluate_kokushi_yaku(const Hand& hand, const WinContext& ctx, const RuleConfig& config);

// 在所有可能的和牌分解中选择番数最高的那一种。
struct BestYakuResult {
    YakuEvaluation eval;
    WinDecomposition decomposition;
    // 对应的听牌形态（两面/嵌张等）。
    WaitType wait_type = WaitType::Ryanmen;
    // 是否为七对子/国士无双形态。
    bool is_chiitoitsu = false;
    bool is_kokushi = false;
};

BestYakuResult find_best_yaku(const Hand& hand, const WinContext& ctx);
// 副露感知版本：闭手 14-3N 张 + N 副露的和牌评分。
// open_melds==0 时与无参版本等价。
BestYakuResult find_best_yaku(const Hand& hand, const WinContext& ctx, int open_melds);

} // namespace mahjong
