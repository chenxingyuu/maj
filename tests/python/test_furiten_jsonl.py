"""回归测试：使用 JSONL 列表验证振听判定是否符合预期。

JSONL 每行一条 JSON，字段说明：
- hand_types: [13 个 tile_type] 当前闭手 13 张牌（不含自摸牌），用种类 ID 表示。
- open_melds: 已有副露面子数，用于向听/听牌计算（当前振听逻辑只看闭手听牌与自家弃牌）。
- discards: 自家河中已经打过的牌种类列表（tile_type）。
- expected_is_tenpai: 期望是否听牌（基于一般型+七对子+国士综合向听数）。
- expected_waits: 期望的听牌种类列表（tile_type），可为空列表。
- expected_is_furiten: 期望是否振听（自家河牌振听：若任一听牌种类已在自家河出现，则为振听）。
"""

import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

import mahjong_cpp as mc  # noqa: E402


def load_cases(path: Path):
    cases = []
    with path.open("r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            cases.append(json.loads(line))
    return cases


def test_furiten_from_jsonl():
    root = Path(__file__).resolve().parents[2]
    jsonl_path = root / "tests" / "jsonl" / "furiten.jsonl"
    cases = load_cases(jsonl_path)

    for idx, case in enumerate(cases):
        hand_types = case["hand_types"]
        open_melds = int(case.get("open_melds", 0))
        discards = case.get("discards", [])

        expected_is_tenpai = case.get("expected_is_tenpai")
        expected_waits = case.get("expected_waits")
        expected_is_furiten = case.get("expected_is_furiten")

        counts = np.zeros(mc.NUM_TILE_TYPES, dtype=np.int32)
        for t in hand_types:
            counts[t] += 1

        shanten_value, waits = mc.analyze_hand(counts, open_melds)
        is_tenpai = shanten_value == 0

        # 自家河牌振听：当前听牌集合非空，且任一听牌在自家河中出现过。
        discard_set = set(discards)
        is_furiten = False
        if is_tenpai and waits:
            for wt in waits:
                if wt in discard_set:
                    is_furiten = True
                    break

        msg = f"case#{idx}: hand_types={hand_types}, discards={discards}, open_melds={open_melds}"

        if expected_is_tenpai is not None:
            assert (
                is_tenpai == expected_is_tenpai
            ), f"{msg}, is_tenpai={is_tenpai}, expected_is_tenpai={expected_is_tenpai}"

        if expected_waits is not None:
            waits_set = set(waits)
            expected_set = set(expected_waits)
            assert (
                waits_set == expected_set
            ), f"{msg}, waits={sorted(waits_set)}, expected_waits={sorted(expected_set)}"

        if expected_is_furiten is not None:
            assert (
                is_furiten == expected_is_furiten
            ), f"{msg}, is_furiten={is_furiten}, expected_is_furiten={expected_is_furiten}"

