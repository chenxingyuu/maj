"""基于规则的简易启发式智能体（贪心地减少向听数）。"""

import numpy as np

from mahjong.env import (
    DISCARD_OFFSET, TSUMO_ID, RON_ID, RIICHI_OFFSET,
    PASS_ID, KYUSHU_ID, NUM_TILE_TYPES,
)


class RuleAgent:
    """启发式智能体：能和牌/立直就优先选择，其次通过弃牌来尽量减少向听数。"""

    def __init__(self, seed=None):
        self._rng = np.random.default_rng(seed)

    def act(self, obs):
        mask = obs["action_mask"]
        legal = np.where(mask > 0)[0]
        if len(legal) == 0:
            return 0

        # 优先级：自摸 > 荣和 > 立直 > 最优弃牌 > 过
        if mask[TSUMO_ID]:
            return TSUMO_ID
        if mask[RON_ID]:
            return RON_ID

        # 立直：选择第一个可用的立直动作
        riichi_actions = [a for a in legal if RIICHI_OFFSET <= a < RIICHI_OFFSET + NUM_TILE_TYPES]
        if riichi_actions:
            return int(self._rng.choice(riichi_actions))

        # 弃牌：在所有合法弃牌中选择（简化实现，Python 端不计算向听）
        discard_actions = [a for a in legal if DISCARD_OFFSET <= a < DISCARD_OFFSET + NUM_TILE_TYPES]
        if discard_actions:
            # 弃牌优先级：先风牌/字牌，再幺九牌，最后中张牌
            best = None
            best_priority = -1
            for a in discard_actions:
                tt = a - DISCARD_OFFSET
                if tt >= 27:  # 字牌
                    p = 3
                elif tt % 9 == 0 or tt % 9 == 8:  # 幺九牌
                    p = 2
                else:
                    p = 1
                if p > best_priority:
                    best_priority = p
                    best = a
            if best is not None:
                return best

        # 兜底策略：在所有合法动作中随机选择
        return int(self._rng.choice(legal))

    def reset(self):
        pass
