from typing import List, Optional

from mahjong.env import MahjongEnv

from apps.cli_game.client.ai_controllers import AIControllers
from apps.cli_game.client.human_controller import choose_human_action
from apps.cli_game.client.render import (
    describe_action,
    render_all_hands,
    render_round_result,
    render_table,
)


def run_game(
    seed: Optional[int] = None,
    human_seat: int = 0,
    custom_wall: Optional[List[int]] = None,
) -> None:
    print("启动日麻对局：1 人类 + 3 AI")
    if seed is not None:
        print(f"使用随机种子: {seed}")
    else:
        print("未指定随机种子，使用默认种子。")

    env = MahjongEnv(seed=seed)
    if custom_wall is None:
        obs, info = env.reset(seed=seed)
    else:
        obs, info = env.reset_with_wall(custom_wall, seed=seed)

    ai_seats = [s for s in range(4) if s != human_seat]
    ai_controllers = AIControllers(seats=ai_seats, base_seed=seed or 0)

    step_count = 0
    while True:
        step_count += 1
        current_player = info["current_player"]
        game = env.game()

        print(f"\n--- 第 {step_count} 手，轮到 {current_player} ---")
        render_table(game, human_seat=human_seat)
        render_all_hands(game, human_seat=human_seat, current_seat=current_player)

        action_mask = obs["action_mask"]

        if current_player == human_seat:
            action_id = choose_human_action(action_mask)
        else:
            action_id = ai_controllers.act(current_player, obs)
            action_desc = describe_action(action_id)
            print(f"AI({current_player}) 选择: {action_desc} (id={action_id})")

        obs, reward, terminated, truncated, info = env.step(action_id)

        # 若本局刚结束，展示一次点数计算过程
        round_result = info.get("last_round_result")
        if round_result is not None:
            render_round_result(round_result, human_seat=human_seat)

        if terminated or truncated:
            print("\n对局结束。")
            final_scores = env.game().get_scores()
            print("最终分数:")
            for seat, score in enumerate(final_scores):
                role = "你" if seat == human_seat else "AI"
                print(f"  座位 {seat} ({role}): {score}")
            break
