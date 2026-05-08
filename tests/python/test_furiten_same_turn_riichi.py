"""H-5 剩余：同巡振聴 / 立直振聴（对河见送）。

同巡：可荣和且未处于振听时选择 Pass，则直到下次自摸前不可荣和。
立直：同上但立直后见送则本局内 furiten_riichi_ron，仅可自摸。
"""

from __future__ import annotations

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

import mahjong_cpp as mc
import pytest


def _deal_wall_indices(dealer: int, who: int) -> list[int]:
    """发牌阶段写入 wall[0..51] 的、发给 `who` 的 13 个下标（dealer 为 0..3）。"""
    out: list[int] = []
    pos = 0
    for _ in range(3):
        for p in range(4):
            w = (dealer + p) % 4
            for _ in range(4):
                if w == who:
                    out.append(pos)
                pos += 1
    for p in range(4):
        w = (dealer + p) % 4
        if w == who:
            out.append(pos)
        pos += 1
    return out


def _place(perm: list[int], wall_pos: int, tile_id: int) -> None:
    j = perm.index(tile_id)
    perm[wall_pos], perm[j] = perm[j], perm[wall_pos]


def _wall_p2_tenpai_3p_ron_only() -> list[int]:
    """庄家 P0；P2 为听 3p(牌种 11) 的门前清；P0 手牌含一张可打的 3p。"""
    perm = list(range(mc.NUM_TILES))
    p2_slots = _deal_wall_indices(0, 2)
    # 123456789m + 12p + 55s（13 张），荣和 3p
    p2_tile_ids = [
        0,
        4,
        8,
        12,
        16,
        20,
        24,
        28,
        32,
        36,
        40,
        88,
        89,
    ]
    assert len(p2_slots) == len(p2_tile_ids)
    for pos, tid in zip(p2_slots, p2_tile_ids, strict=True):
        _place(perm, pos, tid)

    p0_slots = _deal_wall_indices(0, 0)
    # 庄家第一张摸入前已有 13 张：把 wall[0] 换成 3p 的一张（牌种 11 -> id 44）
    _place(perm, p0_slots[0], 44)
    return perm


def test_same_turn_furiten_after_pass_on_ron() -> None:
    g = mc.Game(0)
    g.reset_with_wall(_wall_p2_tenpai_3p_ron_only())
    assert g.dealer() == 0
    assert g.phase() == mc.Phase.AFTER_DRAW
    assert g.current_player() == 0

    # 找到打出 3p（tile_id 44）的舍牌动作
    discard_3p = next(a for a in g.legal_actions() if a.type == mc.ActionType.Discard and a.tile == 44)
    g.step(discard_3p)
    assert g.phase() == mc.Phase.AFTER_DISCARD
    assert g.last_discard_player() == 0
    assert mc.tile_type(g.last_discard()) == 11

    # 仅 P2 可荣和时，current_player 会被设为第一家可荣和者
    assert g.current_player() == 2
    acts = g.legal_actions()
    assert any(a.type == mc.ActionType.Ron for a in acts)
    assert any(a.type == mc.ActionType.Pass for a in acts)

    g.step(next(a for a in acts if a.type == mc.ActionType.Pass))

    assert g.get_player(2).furiten_same_turn is True
    assert g.get_player(2).furiten_riichi_ron is False
    assert g.is_furiten(2) is True
    assert g.ron_waiting_tiles(2) == []

    # 解除同巡：C++ `GameTest` 已覆盖「P2 下次自摸后 furiten_same_turn 清零」；
    # Python 侧仅断言见送瞬间的状态，避免依赖 400 步随机步进（易超时）。