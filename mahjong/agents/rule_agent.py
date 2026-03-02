"""Rule-based agent using simple heuristics (greedy shanten reduction)."""

import numpy as np

from mahjong.env import (
    DISCARD_OFFSET, TSUMO_ID, RON_ID, RIICHI_OFFSET,
    PASS_ID, KYUSHU_ID, NUM_TILE_TYPES,
)


class RuleAgent:
    """Heuristic agent: always win/riichi if possible, discard to minimize shanten."""

    def __init__(self, seed=None):
        self._rng = np.random.default_rng(seed)

    def act(self, obs):
        mask = obs["action_mask"]
        legal = np.where(mask > 0)[0]
        if len(legal) == 0:
            return 0

        # Priority: Tsumo > Ron > Riichi > best discard > pass
        if mask[TSUMO_ID]:
            return TSUMO_ID
        if mask[RON_ID]:
            return RON_ID

        # Riichi: take first available
        riichi_actions = [a for a in legal if RIICHI_OFFSET <= a < RIICHI_OFFSET + NUM_TILE_TYPES]
        if riichi_actions:
            return int(self._rng.choice(riichi_actions))

        # Discard: pick randomly among discards (simplified, no shanten check in Python)
        discard_actions = [a for a in legal if DISCARD_OFFSET <= a < DISCARD_OFFSET + NUM_TILE_TYPES]
        if discard_actions:
            # Prefer discarding honor tiles, then terminals, then middle
            best = None
            best_priority = -1
            for a in discard_actions:
                tt = a - DISCARD_OFFSET
                if tt >= 27:  # honor
                    p = 3
                elif tt % 9 == 0 or tt % 9 == 8:  # terminal
                    p = 2
                else:
                    p = 1
                if p > best_priority:
                    best_priority = p
                    best = a
            if best is not None:
                return best

        # Fallback
        return int(self._rng.choice(legal))

    def reset(self):
        pass
