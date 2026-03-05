"""随机策略智能体：在所有合法动作中均匀随机选择。"""

import numpy as np


class RandomAgent:
    """对所有合法动作使用均匀随机策略的智能体。"""

    def __init__(self, seed=None):
        self._rng = np.random.default_rng(seed)

    def act(self, obs):
        mask = obs["action_mask"]
        legal = np.where(mask > 0)[0]
        if len(legal) == 0:
            return 0
        return int(self._rng.choice(legal))

    def reset(self):
        pass
