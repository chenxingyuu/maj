"""H-7 回归：`calculate_hand_score` 应允许调用方显式指定 `is_dealer`。

当前实现把 `is_dealer = (seat_wind == 0)` 隐式绑死到「自风==东」，但日麻里：
- 庄家恒为东家，没错；
- 但调用方把 `seat_wind` 当成「自风牌种」（0..3）还是「席位序号」存在歧义；
- 子家自摸/荣和与庄家自摸/荣和的点棒计算公式完全不同（庄家收 6 倍，子家
  收 4 倍），错把子家当庄家会让总点数虚高近 50%。

修复方案：
- 新增可选 `is_dealer: Optional[bool]`。`None` 时仍按 `seat_wind==0` 推导
  （旧调用者无感知）；显式传入时以参数为准。
- 测试覆盖：
  1. 默认推导：`seat_wind=0` 对应庄家；`seat_wind=1` 对应子家。
  2. 显式覆盖：`seat_wind=0, is_dealer=False` 应按子家结算。
  3. 显式覆盖：`seat_wind=1, is_dealer=True` 应按庄家结算。
"""

import mahjong_cpp as mc


# 标准平和牌型（4 番 = 立直 + 平和 + 自摸 + 一气通贯）。
# 1m2m3m 4m5m6m 7m8m9m 1p2p3p 9s9s + win 3p (tsumo)
HAND = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 26, 26]
WIN_TILE = 11


def _score(seat_wind, *, is_tsumo=True, is_riichi=True, **kwargs):
    return mc.calculate_hand_score(
        HAND,
        [],
        WIN_TILE,
        is_tsumo,
        round_wind=0,
        seat_wind=seat_wind,
        honba=0,
        riichi_sticks=0,
        is_riichi=is_riichi,
        **kwargs,
    )


def test_default_dealer_inferred_from_seat_wind() -> None:
    """旧默认推导：seat_wind=0 → 庄家；seat_wind=1 → 子家。"""
    han_d, fu_d, base_d, total_d = _score(0)
    han_k, fu_k, base_k, total_k = _score(1)
    assert han_d == han_k, "番数不应受庄家/子家影响"
    assert fu_d == fu_k, "符数同上"
    assert base_d == base_k, "基础点同上"
    # 庄家应当收到比子家更多的点数（庄家是 6×base，子家是 4×base）。
    assert total_d > total_k, f"庄家 {total_d} 应 > 子家 {total_k}"


def test_explicit_is_dealer_false_overrides_seat_wind_zero() -> None:
    """seat_wind=0 但显式 is_dealer=False：应按子家结算。"""
    _, _, _, total_default = _score(0)
    _, _, _, total_explicit_ko = _score(0, is_dealer=False)
    _, _, _, total_seat_one = _score(1)
    assert total_default != total_explicit_ko, (
        "显式 is_dealer=False 必须改变结算结果，否则参数无效"
    )
    assert total_explicit_ko == total_seat_one, (
        "显式按子家算应与 seat_wind=1 推导出的子家结果一致"
    )


def test_explicit_is_dealer_true_overrides_nonzero_seat_wind() -> None:
    """seat_wind=1 但显式 is_dealer=True：应按庄家结算。"""
    _, _, _, total_default = _score(1)
    _, _, _, total_explicit_oya = _score(1, is_dealer=True)
    _, _, _, total_seat_zero = _score(0)
    assert total_default != total_explicit_oya, (
        "显式 is_dealer=True 必须改变结算结果，否则参数无效"
    )
    assert total_explicit_oya == total_seat_zero, (
        "显式按庄家算应与 seat_wind=0 推导出的庄家结果一致"
    )
