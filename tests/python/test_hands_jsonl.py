"""回归测试：使用 JSONL 列表验证手牌向听数与听牌是否符合预期。"""

import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, "/Users/chenxingyu/work/chenxingyu/maj")

import mahjong_cpp as mc  # noqa: E402


def load_cases(path: Path):
    cases = []
    with path.open("r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            data = json.loads(line)
            cases.append(data)
    return cases


def test_hands_from_jsonl():
    root = Path(__file__).resolve().parents[2]
    jsonl_path = root / "tests" / "jsonl" / "hands.jsonl"
    cases = load_cases(jsonl_path)

    for idx, case in enumerate(cases):
        hand_types = case["hand_types"]  # List[int], tile_type IDs
        open_melds = int(case.get("open_melds", 0))
        expected_shanten = case.get("expected_shanten", None)
        expected_waits = case.get("expected_waits", None)

        counts = np.zeros(mc.NUM_TILE_TYPES, dtype=np.int32)
        for t in hand_types:
            counts[t] += 1

        shanten_value, waits = mc.analyze_hand(counts, open_melds)

        msg_prefix = f"case#{idx}: hand_types={hand_types}, open_melds={open_melds}"

        if expected_shanten is not None:
            assert (
                shanten_value == expected_shanten
            ), f"{msg_prefix}, shanten={shanten_value}, expected={expected_shanten}"

        if expected_waits is not None:
            waits_set = set(waits)
            expected_set = set(expected_waits)
            assert (
                waits_set == expected_set
            ), f"{msg_prefix}, waits={sorted(waits_set)}, expected={sorted(expected_set)}"

