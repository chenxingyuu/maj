"""回归测试：使用 JSONL 列表验证和牌点数计算（番、符、基本点、收付点）是否符合预期。

JSONL 每行一条 JSON，字段说明：
- hand_tiles: [14 个 tile_type] 和了时的 14 张牌（含和了牌）。
- open_melds: 副露列表，每项 {"type": "chi"|"pon"|"minkan"|"ankan"|"kakan", "tiles": [t1,t2,t3] 或 [t1..t4]}，t 为 tile_type。
- win_tile: 和了牌 tile_type。
- is_tsumo: true=自摸，false=荣和。
- round_wind, seat_wind: 0=东 1=南（场风/自风）。庄家由自风推导：东家(seat_wind=0)为庄家。
- honba, riichi_sticks: 本场数、立直棒数。
- is_riichi, is_double_riichi, is_ippatsu, is_tenhou, is_chiihou, is_rinshan, is_chankan, is_haitei, is_houtei: 可选，默认 false。
- expected_han, expected_fu, expected_base_points, expected_total_points: 期望值，出现则断言。
"""

import json
import sys
from pathlib import Path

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


def test_scores_from_jsonl():
    root = Path(__file__).resolve().parents[2]
    jsonl_path = root / "tests" / "jsonl" / "scores.jsonl"
    cases = load_cases(jsonl_path)

    for idx, case in enumerate(cases):
        hand_tiles = case["hand_tiles"]
        open_melds = case.get("open_melds", [])
        win_tile = case["win_tile"]
        is_tsumo = case.get("is_tsumo", True)
        round_wind = int(case.get("round_wind", 0))
        seat_wind = int(case.get("seat_wind", 0))
        honba = int(case.get("honba", 0))
        riichi_sticks = int(case.get("riichi_sticks", 0))
        is_riichi = case.get("is_riichi", False)
        is_double_riichi = case.get("is_double_riichi", False)
        is_ippatsu = case.get("is_ippatsu", False)
        is_tenhou = case.get("is_tenhou", False)
        is_chiihou = case.get("is_chiihou", False)
        is_rinshan = case.get("is_rinshan", False)
        is_chankan = case.get("is_chankan", False)
        is_haitei = case.get("is_haitei", False)
        is_houtei = case.get("is_houtei", False)

        expected_han = case.get("expected_han")
        expected_fu = case.get("expected_fu")
        expected_base_points = case.get("expected_base_points")
        expected_total_points = case.get("expected_total_points")

        han, fu, base_points, total_points = mc.calculate_hand_score(
            hand_tiles,
            open_melds,
            win_tile,
            is_tsumo,
            round_wind,
            seat_wind,
            honba,
            riichi_sticks,
            is_riichi,
            is_double_riichi,
            is_ippatsu,
            is_tenhou,
            is_chiihou,
            is_rinshan,
            is_chankan,
            is_haitei,
            is_houtei,
        )

        msg = f"case#{idx}: hand_tiles={hand_tiles}, win_tile={win_tile}"

        if expected_han is not None:
            assert han == expected_han, f"{msg}, han={han}, expected_han={expected_han}"

        if expected_fu is not None:
            assert fu == expected_fu, f"{msg}, fu={fu}, expected_fu={expected_fu}"

        if expected_base_points is not None:
            assert (
                base_points == expected_base_points
            ), f"{msg}, base_points={base_points}, expected_base_points={expected_base_points}"

        if expected_total_points is not None:
            assert (
                total_points == expected_total_points
            ), f"{msg}, total_points={total_points}, expected_total_points={expected_total_points}"
