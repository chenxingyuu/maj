from typing import List, Optional, Set, Tuple

import numpy as np
import mahjong_cpp as mc

from mahjong.env import (
    DISCARD_OFFSET,
    CHI_OFFSET,
    PON_OFFSET,
    KAN_OFFSET,
    RIICHI_OFFSET,
    TSUMO_ID,
    RON_ID,
    PASS_ID,
    KYUSHU_ID,
    NUM_TILE_TYPES,
)

from apps.cli_game.client.tile_utils import hand_from_counts, tile_label


SEAT_NAMES = ["东", "南", "西", "北"]


def _compute_tenpai_and_furiten(
    hand_counts_14: np.ndarray,
    open_melds_count: int,
    discard_tile_types: List[int],
) -> Tuple[bool, Set[int], Set[int]]:
    """根据当前 14 张手牌与副露数，计算是否听牌、听哪些牌、其中哪些为振听。

    返回 (is_tenpai, all_waits, furiten_waits)。
    """
    all_waits: Set[int] = set()
    for t in range(mc.NUM_TILE_TYPES):
        if hand_counts_14[t] <= 0:
            continue
        counts_13 = np.array(hand_counts_14, dtype=np.int32)
        counts_13[t] -= 1
        shanten, waits = mc.analyze_hand(counts_13, open_melds_count)
        if shanten == 0:
            all_waits.update(waits)
    discard_set = set(discard_tile_types)
    furiten_waits = all_waits & discard_set
    return (len(all_waits) > 0, all_waits, furiten_waits)


def render_table(game, human_seat: int) -> None:
    round_wind = game.round_wind()
    round_number = game.round_number()
    honba = game.honba()
    riichi_sticks = game.riichi_sticks()
    scores = game.get_scores()
    dora_indicators = game.get_dora_indicators()

    print("=" * 60)
    print(
        f"场风: {SEAT_NAMES[round_wind]}    局: {round_number + 1}    "
        f"本场: {honba}    供托: {riichi_sticks}"
    )
    if dora_indicators:
        dora_labels: List[str] = []
        for tid in dora_indicators:
            tt = mc.tile_type(tid)
            dora_labels.append(tile_label(tt))
        print("宝牌指示牌: " + " ".join(dora_labels))
    print("-" * 60)

    for seat in range(4):
        player = game.get_player(seat)
        marker = "你" if seat == human_seat else "AI"
        riichi_flag = "立直" if player.riichi else ""
        seat_name = SEAT_NAMES[seat]
        print(
            f"[{seat_name}] {marker}  分数: {scores[seat]}  {riichi_flag}"
        )

        # Discards
        discards: List[str] = []
        for tid in player.discards:
            tt = mc.tile_type(tid)
            discards.append(tile_label(tt))
        if discards:
            print("  河: " + " ".join(discards))
        else:
            print("  河: (无)")

        # Melds (chi/pon/kan)
        meld_strs: List[str] = []
        for meld in player.melds:
            tiles = []
            for tid in meld.get_tiles():
                tt = mc.tile_type(tid)
                tiles.append(tile_label(tt))
            meld_strs.append("".join(tiles))
        if meld_strs:
            print("  副露: " + "  ".join(meld_strs))
        else:
            print("  副露: (无)")

        print()


def render_all_hands(game, human_seat: int, current_seat: int) -> None:
    print("手牌状态（调试用，包含所有玩家）:")
    for seat in range(4):
        player = game.get_player(seat)
        counts = player.get_hand_counts()
        hand_str = hand_from_counts(counts)
        marker = "你" if seat == human_seat else f"AI{seat}"
        seat_name = SEAT_NAMES[seat]

        extra = ""
        if seat == current_seat:
            drawn = player.drawn_tile()
            if drawn >= 0:
                tt = mc.tile_type(drawn)
                extra = f"  摸: {tile_label(tt)}"

        tenpai_info = ""
        if seat == human_seat:
            try:
                counts = np.array(player.get_hand_counts(), dtype=np.int32)
                total = int(counts.sum())
                open_melds_count = len(player.melds)
                discard_tile_types = [mc.tile_type(int(tid)) for tid in player.discards]
                if total == 14:
                    is_tenpai, all_waits, furiten_waits = _compute_tenpai_and_furiten(
                        counts, open_melds_count, discard_tile_types
                    )
                elif total == 13:
                    shanten, waits = mc.analyze_hand(counts, open_melds_count)
                    is_tenpai = shanten == 0
                    all_waits = set(waits)
                    furiten_waits = all_waits & set(discard_tile_types)
                else:
                    is_tenpai, all_waits, furiten_waits = False, set(), set()

                if total in (13, 14):
                    if is_tenpai:
                        wait_labels = [tile_label(w) for w in sorted(all_waits)]
                        tenpai_info = "  听牌: " + " ".join(wait_labels)
                        if furiten_waits:
                            furiten_labels = [tile_label(w) for w in sorted(furiten_waits)]
                            tenpai_info += "  |  振听: " + " ".join(furiten_labels)
                    else:
                        tenpai_info = "  未听牌"
            except Exception:
                tenpai_info = ""

        print(
            f"  [{seat_name}] {marker}: "
            f"{hand_str if hand_str else '(空)'}{extra}{tenpai_info}"
        )
    print()


def render_round_result(round_result, human_seat: int) -> None:
    """在自摸 / 荣和后展示点数计算过程。"""
    if round_result is None or round_result.is_draw:
        return

    winner: int = getattr(round_result, "winner", -1)
    loser: int = getattr(round_result, "loser", -1)
    is_tsumo: bool = getattr(round_result, "is_tsumo", False)

    changes = round_result.get_score_changes()

    print("=" * 60)
    print("本局结算：")

    # 基本信息
    if 0 <= winner < 4:
        winner_marker = "你" if winner == human_seat else "AI"
        print(
            f"  和牌者: [{SEAT_NAMES[winner]}] {winner_marker} "
            f"({'自摸' if is_tsumo else '荣和'})"
        )

    if not is_tsumo and 0 <= loser < 4:
        loser_marker = "你" if loser == human_seat else "AI"
        print(f"  放铳者: [{SEAT_NAMES[loser]}] {loser_marker}")

    # 番 / 符 / 役 / 役满等
    han: int = getattr(round_result, "han", 0)
    fu: int = getattr(round_result, "fu", 0)
    base_points: int = getattr(round_result, "base_points", 0)
    total_points: int = getattr(round_result, "total_points", 0)
    limit_name: str = getattr(round_result, "limit_name", "")
    is_yakuman: bool = getattr(round_result, "is_yakuman", False)

    if han > 0 or fu > 0:
        legend = f"{han} 番"
        if fu > 0:
            legend += f" {fu} 符"
        if limit_name:
            legend += f" ({limit_name})"
        print(f"  番符: {legend}")

    yakus = getattr(round_result, "yakus", None)
    if yakus:
        yaku_strs: List[str] = []
        for y in yakus:
            # y.name 内已经是日文役名
            tag = f"{y.name}({y.han}番)"
            if getattr(y, "is_yakuman", False):
                tag = f"{y.name}(役满)"
            yaku_strs.append(tag)
        if yaku_strs:
            print("  役: " + " / ".join(yaku_strs))

    if base_points > 0:
        print(f"  基本点: {base_points}")
    if total_points != 0:
        print(f"  得点总计(含本场与立直棒): {total_points}")

    # 各家点数变化
    print("  点数变化:")
    for seat in range(4):
        delta = int(changes[seat])
        if delta == 0:
            continue
        marker = "你" if seat == human_seat else "AI"
        sign = "+" if delta > 0 else ""
        print(f"    [{SEAT_NAMES[seat]}] {marker}: {sign}{delta}")

    print("=" * 60)


def describe_action(action_id: int) -> str:
    if action_id == TSUMO_ID:
        return "自摸"
    if action_id == RON_ID:
        return "荣和"
    if action_id == PASS_ID:
        return "过"
    if action_id == KYUSHU_ID:
        return "九种九牌"

    if DISCARD_OFFSET <= action_id < DISCARD_OFFSET + NUM_TILE_TYPES:
        tt = action_id - DISCARD_OFFSET
        return f"打 {tile_label(tt)}"

    if RIICHI_OFFSET <= action_id < RIICHI_OFFSET + NUM_TILE_TYPES:
        tt = action_id - RIICHI_OFFSET
        return f"立直 打 {tile_label(tt)}"

    if PON_OFFSET <= action_id < PON_OFFSET + NUM_TILE_TYPES:
        tt = action_id - PON_OFFSET
        return f"碰 {tile_label(tt)}"

    if KAN_OFFSET <= action_id < KAN_OFFSET + NUM_TILE_TYPES:
        # target index is already tile-type-like in env encoding
        tt = action_id - KAN_OFFSET
        return f"杠 {tile_label(tt)}"

    if CHI_OFFSET <= action_id < CHI_OFFSET + 21:
        idx = action_id - CHI_OFFSET
        suit = idx // 7
        num = idx % 7
        start = suit * 9 + num
        tiles = [
            tile_label(start),
            tile_label(start + 1),
            tile_label(start + 2),
        ]
        return "吃 " + "-".join(tiles)

    return f"未知动作 {action_id}"


def render_action_choices(legal_actions) -> None:
    print("可选动作:")
    for idx, aid in enumerate(legal_actions):
        desc = describe_action(aid)
        print(f"  [{idx}] {desc}")
    print()
