"""Random agent that uniformly selects from legal actions."""

import numpy as np


class RandomAgent:
    """Uniformly random policy over legal actions."""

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
