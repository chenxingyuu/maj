"""状态机不变量测试：覆盖 BUGS.md C-3 / C-4。

- C-3 (`do_draw` 在引发流局后破坏 phase)：保证任何 step 后 phase 都不会停留在
  `ROUND_START`（这是初始化状态，正常对局过程中绝不应当出现）。
- C-4 (`generate_call_actions` 在空墙时双调用 `start_round`)：通过 Game 暴露的
  `round_start_count()` 探针，验证一局结束最多只触发一次 `start_round`。
"""

import random

import mahjong_cpp as mc


VALID_AFTER_STEP_PHASES = {
    mc.Phase.AFTER_DRAW,
    mc.Phase.AFTER_CHI_PON,
    mc.Phase.AFTER_DISCARD,
    mc.Phase.AFTER_ANKAN,
    mc.Phase.AFTER_KAKAN,
}


def _play_many_steps(seed: int, max_steps: int = 5000):
    g = mc.Game(seed)
    g.reset()
    rng = random.Random(seed * 31 + 7)

    last_round_start_count = g.round_start_count()
    last_round_number = g.round_number()
    last_honba = g.honba()

    steps = 0
    deltas_per_round = []

    while not g.is_game_over() and steps < max_steps:
        actions = g.legal_actions()
        assert actions, (
            f"step={steps} seed={seed} 未结束但 legal_actions 为空 "
            f"(phase={g.phase()})"
        )

        chosen = rng.choice(actions)
        g.step(chosen)
        steps += 1

        # 不变量 1：每一步之后，要么游戏结束，要么 phase 是合法的对局中状态。
        if g.is_game_over():
            assert g.phase() == mc.Phase.GAME_OVER
            break
        assert g.phase() in VALID_AFTER_STEP_PHASES, (
            f"step={steps} seed={seed} phase={g.phase()} 不在合法集合中——"
            "通常意味着 do_draw / generate_call_actions 在流局后错误地复位了 phase"
        )

        # 不变量 2：每一局结束（round_number/honba 任一变动）应当且只应当对应一次
        # `start_round` 增量，否则就是 C-4 的双 start_round。
        cur_round_start = g.round_start_count()
        cur_round_number = g.round_number()
        cur_honba = g.honba()
        round_changed = (
            cur_round_number != last_round_number or cur_honba != last_honba
        )
        if round_changed:
            delta = cur_round_start - last_round_start_count
            deltas_per_round.append(delta)
            assert delta == 1, (
                f"step={steps} seed={seed} 一局结束触发了 {delta} 次 start_round——"
                "C-4：generate_call_actions 流局后又重复调用 start_round"
            )
            last_round_number = cur_round_number
            last_honba = cur_honba
            last_round_start_count = cur_round_start

    return steps, deltas_per_round


def test_phase_never_stays_at_round_start_after_step() -> None:
    """跨 100 个 seed 跑随机对局，每一步后 phase 必须是合法的对局中状态。

    若 C-3 退化（do_draw 流局后把 phase 覆盖回 ROUND_START）会立刻抛出。
    """
    for seed in range(100):
        steps, _deltas = _play_many_steps(seed, max_steps=4000)
        assert steps > 0


def test_round_starts_exactly_once_per_round_transition() -> None:
    """跨 200 个 seed 跑随机对局，每一次 round_number / honba 变化只对应一次 start_round。

    这是 C-4 的回归保护：当前 generate_call_actions 在空墙时会先调一次
    end_round_draw（内部已经 start_round 过一次），紧接着又外层再调一次，
    导致同一次"局结束"对应两次 start_round。
    """
    total_round_transitions = 0
    for seed in range(200):
        _steps, deltas = _play_many_steps(seed, max_steps=4000)
        total_round_transitions += len(deltas)
    # 200 个 seed 至少应当跨过若干次 round 切换。
    assert total_round_transitions > 0, (
        "200 个 seed 都没有跨过任何一次 round_number/honba 变化，"
        "测试本身没覆盖到目标路径"
    )
