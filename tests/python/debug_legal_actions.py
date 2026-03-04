import sys
from typing import List, Optional

import mahjong_cpp as mc


def format_action(action: mc.Action) -> str:
    """把 C++ Action 格式化成人类可读字符串。"""
    at = action.type
    name = str(at)

    tile_str = ""
    tile = getattr(action, "tile", -1)
    if tile >= 0:
        try:
            tile_str = mc.tile_to_string(tile)
        except Exception:
            tile_str = f"tile={tile}"

    target_str = ""
    if hasattr(action, "target"):
        target_val = getattr(action, "target")
        target_str = f" target={target_val}"

    if tile_str:
        return f"{name} ({tile_str}){target_str}"
    return f"{name}{target_str}"


def debug_game(seed: int = 1, max_steps: int = 1000) -> None:
    """逐步打印整局的 legal_actions，用于检查是否出现 Ron。"""
    game = mc.Game(seed)
    game.reset()

    print(f"== debug_game seed={seed} ==")
    print("初始分數:", list(game.get_scores()))
    print()

    steps = 0
    while not game.is_game_over() and steps < max_steps:
        steps += 1
        current_player = game.current_player()
        round_wind = game.round_wind()
        round_number = game.round_number()
        honba = game.honba()

        print(f"--- step {steps} ---")
        print(
            f"場風={round_wind} 局={round_number} 本場={honba} "
            f"當前玩家={current_player} phase={game.phase()}"
        )

        actions: List[mc.Action] = game.legal_actions()
        if not actions:
            print("legal_actions: [] (無合法動作)")
            break

        print("legal_actions:")
        for idx, action in enumerate(actions):
            desc = format_action(action)
            print(f"  [{idx}] {desc}")

        # 簡單起見，這裡總是選擇列表中的第一個動作繼續推進局面。
        chosen = actions[0]
        print("選擇動作:", format_action(chosen))
        game.step(chosen)
        print()

    print("== 結束 ==")
    print("最終分數:", list(game.get_scores()))


def main(argv: Optional[List[str]] = None) -> None:
    if argv is None:
        argv = sys.argv[1:]

    seed = 1
    if argv:
        try:
            seed = int(argv[0])
        except ValueError:
            print(f"無法解析 seed '{argv[0]}', 使用默認 seed=1")

    debug_game(seed=seed)


if __name__ == "__main__":
    main()

