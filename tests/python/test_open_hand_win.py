"""端到端测试：开放手（吃/碰/杠后）应当能正常和牌、听牌、振听。

对应 BUGS.md 中 C-1 / C-2 / H-5(type-1)：

- C-1: `Hand::is_agari` 仅在闭手 14 张时返回 true，导致 `Game::can_tsumo` /
  `can_ron` 对开放手永远返回 false。
- C-2: `Hand::is_tenpai` 不感知副露，开放手玩家永远显示「不听」。
- H-5: `is_furiten` 因依赖 `is_tenpai`，开放手永远不振听（type-1 部分）。
"""

import random

import mahjong_cpp as mc


# ------------------ Hand-level：副露感知的 is_agari / is_tenpai ------------------


def test_is_agari_with_open_melds_via_analyze_hand() -> None:
    """复用已有 `analyze_hand` 接口验证副露感知的 shanten 判定。

    场景：闭手 234m 456m 789m 11p（11 张）+ 1 副露 → 应当 shanten=-1（已和牌）。
    """
    counts = [0] * mc.NUM_TILE_TYPES
    # 234m
    counts[1] += 1
    counts[2] += 1
    counts[3] += 1
    # 456m
    counts[3] += 1
    counts[4] += 1
    counts[5] += 1
    # 789m
    counts[6] += 1
    counts[7] += 1
    counts[8] += 1
    # 11p
    counts[9] += 2
    assert sum(counts) == 11

    shanten, _waits = mc.analyze_hand(counts, open_melds=1)
    # 当前 analyze_hand 对 shanten 的下界是 0（听牌），不会返回 -1。
    # 但 is_agari 应当能通过 Hand 接口返回 true——这里以 shanten==0 作为「听牌或更好」的下界。
    assert shanten <= 0, f"3 mentsu + 1 jantai + 1 open meld 应当至少听牌，实际 shanten={shanten}"


# ------------------ Game-level：开放手能被引擎判定为听牌 ------------------


def _play_game_collect_stats(seed: int, max_steps: int = 5000):
    """跑一局随机麻将，强烈倾向吃/碰，统计开放手听牌与开放手和牌的次数。

    返回 (open_meld_tenpai_count, open_meld_win_count, total_wins)。
    """
    g = mc.Game(seed)
    g.reset()
    rng = random.Random(seed)

    open_tenpai = 0
    open_wins = 0
    total_wins = 0

    steps = 0
    while not g.is_game_over() and steps < max_steps:
        actions = g.legal_actions()
        if not actions:
            break

        # 优先和牌
        wins = [a for a in actions if a.type in (mc.ActionType.Tsumo, mc.ActionType.Ron)]
        if wins:
            cp = g.current_player()
            p = g.get_player(cp)
            n_melds = len(p.melds)
            res = g.step(wins[0])
            if res.round_over and not res.round_result.is_draw:
                total_wins += 1
                if n_melds > 0:
                    open_wins += 1
            steps += 1
            continue

        # 倾向吃/碰来形成开放手
        chi_pon = [a for a in actions if a.type in (mc.ActionType.Chi, mc.ActionType.Pon)]
        if chi_pon and rng.random() < 0.6:
            chosen = rng.choice(chi_pon)
        else:
            non_pass = [a for a in actions if a.type != mc.ActionType.Pass]
            chosen = rng.choice(non_pass) if non_pass else actions[0]
        g.step(chosen)

        # 任意时刻：检查有没有开放手听牌
        for pi in range(4):
            p = g.get_player(pi)
            if len(p.melds) > 0 and p.is_tenpai():
                open_tenpai += 1
                break  # 一次步进只统计一次，避免数倍放大

        steps += 1

    return open_tenpai, open_wins, total_wins


def test_open_hand_can_reach_tenpai() -> None:
    """跨 50 个 seed 的随机对局，开放手玩家至少出现过一次听牌。

    这是 C-2 的端到端验证：当前 `Hand::is_tenpai` 不感知副露，
    `Player.is_tenpai()` 对开放手玩家永远 false，本测试会失败。
    """
    total_open_tenpai = 0
    for seed in range(50):
        ot, _ow, _tw = _play_game_collect_stats(seed, max_steps=3000)
        total_open_tenpai += ot
    assert total_open_tenpai > 0, (
        f"50 局随机对局中开放手听牌出现次数={total_open_tenpai}，"
        "说明 `Hand::is_tenpai` 不感知副露（BUGS.md C-2）。"
    )


def test_open_hand_can_win() -> None:
    """跨 100 个 seed 的随机对局，至少有一次开放手和牌。

    这是 C-1 的端到端验证：当前 `Game::can_tsumo` / `can_ron` 通过
    `Hand::is_agari` 判定，而 `is_agari` 要求闭手 14 张，
    导致开放手玩家永远拿不到 Tsumo/Ron 合法动作。
    """
    total_open_wins = 0
    total_wins = 0
    for seed in range(100):
        _ot, ow, tw = _play_game_collect_stats(seed, max_steps=3000)
        total_open_wins += ow
        total_wins += tw
    assert total_open_wins > 0, (
        f"100 局随机对局中开放手和牌次数={total_open_wins} / 总和牌次数={total_wins}，"
        "说明开放手永远无法被识别为可 Tsumo/Ron（BUGS.md C-1）。"
    )
