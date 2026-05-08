"""C-5 回归：`Wall::set_tiles`（通过 `Game.reset_with_wall` 暴露）必须校验输入是
0..135 的真排列，对长度错误 / 含重复 / 含越界元素的输入一律 throw。

当前实现只 `std::sort` 了一份拷贝就直接拷回，没有与 `iota(0..135)` 比对，
因此重复和越界都能静默通过——下游"每种牌至多 4 张"的不变量瞬间被破坏。
"""

import random

import pytest

import mahjong_cpp as mc


VALID_PERMUTATION = list(range(mc.NUM_TILES))


def test_reset_with_wall_accepts_valid_permutation() -> None:
    g = mc.Game(0)
    g.reset_with_wall(VALID_PERMUTATION)
    assert g.is_game_over() is False
    # 一局开始即处于 AFTER_DRAW（庄家已摸第 14 张）。
    assert g.phase() == mc.Phase.AFTER_DRAW


def test_reset_with_wall_accepts_shuffled_permutation() -> None:
    g = mc.Game(0)
    rng = random.Random(123)
    perm = list(VALID_PERMUTATION)
    rng.shuffle(perm)
    g.reset_with_wall(perm)
    assert g.phase() == mc.Phase.AFTER_DRAW


def test_reset_with_wall_rejects_wrong_length_short() -> None:
    g = mc.Game(0)
    with pytest.raises((ValueError, RuntimeError)):
        g.reset_with_wall(list(range(135)))


def test_reset_with_wall_rejects_wrong_length_long() -> None:
    g = mc.Game(0)
    with pytest.raises((ValueError, RuntimeError)):
        g.reset_with_wall(list(range(137)))


def test_reset_with_wall_rejects_duplicates() -> None:
    """关键 case：把 tile_id=0 重复一次，丢掉 tile_id=135。

    当前 bug 让这种输入静默通过，下游会出现"5 张同种牌"，向听 / decompose 全部走到
    未定义状态。
    """
    g = mc.Game(0)
    bad = list(VALID_PERMUTATION)
    bad[135] = 0  # tile_id 0 出现两次，tile_id 135 缺失
    with pytest.raises((ValueError, RuntimeError)):
        g.reset_with_wall(bad)


def test_reset_with_wall_rejects_out_of_range_negative() -> None:
    g = mc.Game(0)
    bad = list(VALID_PERMUTATION)
    bad[0] = -1
    with pytest.raises((ValueError, RuntimeError)):
        g.reset_with_wall(bad)


def test_reset_with_wall_rejects_out_of_range_high() -> None:
    g = mc.Game(0)
    bad = list(VALID_PERMUTATION)
    bad[0] = 200
    with pytest.raises((ValueError, RuntimeError)):
        g.reset_with_wall(bad)
