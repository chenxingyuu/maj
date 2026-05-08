from typing import List

from apps.cli_game.client.render import render_action_choices


def choose_human_action(action_mask) -> int:
    legal_actions: List[int] = [
        idx for idx, v in enumerate(action_mask) if v
    ]
    if not legal_actions:
        return 0

    render_action_choices(legal_actions)

    while True:
        try:
            raw = input("请输入动作编号: ").strip()
            choice = int(raw)
        except ValueError:
            print("输入必须是整数编号，请重试。")
            continue

        if 0 <= choice < len(legal_actions):
            return int(legal_actions[choice])

        print("编号超出范围，请重试。")
