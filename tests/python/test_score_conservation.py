"""得点守恒不变量 / Ron-with-riichi 测试。

一局/一整场对局结束时，四家得分总和必须 == 初始总分（守恒）。日麻没有"凭空生
点"或"凭空丢点"的机制：所有点棒变化要么是玩家间转移，要么经由立直池中转，最
终全部回到玩家手中。

`Game::end_round_win` 当前在 Ron 分支里写的是
```
score_changes[winner] = score.total_points;
score_changes[loser]  = -score.total_points;
```
而 `score.total_points` 包含了 `riichi_bonus = riichi_sticks * deposit`。
立直棒早就在宣告时从立直玩家自身扣除并入池了——再让点炮者承担一次 riichi_bonus，
就等于凭空把 `riichi_bonus` 从场上抽走，破坏了守恒（BUGS.md H-3 层下隐藏的
"Ron 不正确消耗立直池"）。
"""

import random

import mahjong_cpp as mc

STARTING_TOTAL = 25000 * 4


def _play_random_to_completion(seed: int, max_steps: int = 10000) -> tuple[int, int]:
    """跑到对局结束。返回 (四家终局总分, 终局时立直棒池剩余值)。

    日麻有"流れリーチ"——若一局以流局结束，立直棒池可能跨局保留。终局时若池中
    仍有立直棒，按规则配置可能归头家或被丢弃。这里为了测点棒守恒，把池中剩余
    也算回总账：四家分数 + 池中剩余 必须 == 起始 100000。
    """
    g = mc.Game(seed)
    g.reset()
    rng = random.Random(seed * 7 + 11)
    steps = 0
    while not g.is_game_over() and steps < max_steps:
        actions = g.legal_actions()
        if not actions:
            break
        # 偏好和牌动作，使 ron / 立直 路径有机会触发。
        wins = [a for a in actions if a.type in (mc.ActionType.Tsumo, mc.ActionType.Ron)]
        riichis = [a for a in actions if a.type == mc.ActionType.Riichi]
        if wins:
            chosen = wins[0]
        elif riichis and rng.random() < 0.6:
            chosen = rng.choice(riichis)
        else:
            chosen = rng.choice(actions)
        g.step(chosen)
        steps += 1
    total_scores = sum(int(s) for s in g.get_scores())
    pot = int(g.riichi_sticks()) * 1000  # 默认 deposit = 1000
    return total_scores, pot


def test_total_score_conserves_across_full_hanchan() -> None:
    """跨 80 个 seed 跑到对局结束，"四家得分 + 池中剩余立直棒" 必须 == 100000。

    若 Ron 路径误把 riichi_bonus 摊到点炮者身上（H-3 隐藏 bug），每发生一次"立直
    后被 ron"事件就会从场上抽走 1000 点，导致总分守恒失败。
    """
    drift_seeds = []
    for seed in range(80):
        total, pot = _play_random_to_completion(seed)
        if total + pot != STARTING_TOTAL:
            drift_seeds.append((seed, total, pot))
    assert not drift_seeds, (
        "下列 seed 在终局时四家分 + 立直池 != 100000，疑似 Ron-with-riichi 双扣 bug：\n"
        + "\n".join(f"  seed={s} total={t} pot={p}" for s, t, p in drift_seeds[:10])
    )
