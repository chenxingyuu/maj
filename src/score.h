#pragma once
#include "yaku.h"
#include "rule_config.h"

namespace mahjong {

// 单次和牌的计分结果（番数、符数、基本点与具体点棒收支）。
struct ScoreResult {
    // 役种合计番数。
    int han = 0;
    // 符数（一般为 20/25/30/40/50/60 等）。
    int fu = 0;
    // 基本点（未乘以庄家/闲家的系数）。
    int base_points = 0;
    // 本次和牌合计获得的点数（含本场与立直棒）。
    int total_points = 0;
    // 是否为役满和牌。
    bool is_yakuman = false;
    // 役满个数（复合役满时 > 1）。
    int yakuman_count = 0;
    // 倍满/跳满/满贯等番型上限名称。
    std::string limit_name;

    // 点棒分配说明（从他家处获得多少点）：
    // - 自摸: 子家各付 ko_payment，庄家付 oya_payment
    // - 荣和: 放铳者一次性支付 total_points
    int ko_payment = 0;
    int oya_payment = 0;
};

// 根据和牌结构与听牌形态计算符数。
int calculate_fu(const Hand& hand, const WinDecomposition& dec,
                 const WinContext& ctx, WaitType wait);

// 根据番数与符数计算基本点，并考虑满贯以上的封顶规则。
int calculate_base_points(int han, int fu);

// 结合番、符、庄家与否、本场数、立直棒等，计算完整的点棒收支。
ScoreResult calculate_score(const BestYakuResult& yaku_result,
                            const WinContext& ctx,
                            bool is_dealer,
                            int honba, int riichi_sticks);

// 参数化规则版本：允许通过 RuleConfig 自定义本场加点、立直棒押金以及役满倍数策略。
ScoreResult calculate_score(const BestYakuResult& yaku_result,
                            const WinContext& ctx,
                            bool is_dealer,
                            int honba, int riichi_sticks,
                            const RuleConfig& config);

// 点数向上取整到 100 点单位。
int round_up_100(int points);

} // namespace mahjong
