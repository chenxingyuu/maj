import argparse
from pathlib import Path
from typing import List, Optional

import mahjong_cpp as mc

from apps.cli_game.client.game_loop import run_game


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Maj Japanese Mahjong CLI client")
    parser.add_argument(
        "--seed",
        type=int,
        default=None,
        help="Random seed for reproducible games",
    )
    parser.add_argument(
        "--human-seat",
        type=int,
        default=0,
        choices=[0, 1, 2, 3],
        help="Seat index for human player (0-3), default 0",
    )
    parser.add_argument(
        "--wall-file",
        type=str,
        default=None,
        help=(
            "Path to a text file containing 136 tile IDs (0..135) "
            "for a fully customized wall, separated by spaces and/or commas."
        ),
    )
    return parser.parse_args()


def _load_custom_wall(path: str) -> List[int]:
    p = Path(path)
    if not p.is_file():
        raise FileNotFoundError(f"自定义牌谱文件不存在: {p}")

    text = p.read_text(encoding="utf-8")
    # 支持空白和逗号分隔
    tokens = text.replace(",", " ").split()
    tiles: List[int] = []
    for tok in tokens:
        tiles.append(int(tok))

    if len(tiles) != mc.NUM_TILES:
        raise ValueError(
            f"自定义牌谱需要恰好 {mc.NUM_TILES} 个整数，但读取到 {len(tiles)} 个。"
        )
    return tiles


def main(seed: Optional[int] = None) -> None:
    args = parse_args()
    game_seed = seed if seed is not None else args.seed

    custom_wall: Optional[List[int]] = None
    if args.wall_file is not None:
        custom_wall = _load_custom_wall(args.wall_file)

    run_game(
        seed=game_seed,
        human_seat=args.human_seat,
        custom_wall=custom_wall,
    )


if __name__ == "__main__":
    main()
