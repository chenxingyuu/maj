"""Gymnasium environment for Japanese Mahjong (Riichi Mahjong)."""

import gymnasium as gym
import numpy as np
from gymnasium import spaces

import mahjong_cpp as mc

NUM_TILE_TYPES = 34
NUM_ACTION_TYPES = 11  # ActionType enum count

# Action space layout (total ~181):
# 0-33:   Discard tile type 0-33
# 34-53:  Chi patterns (20 possible: 7 per suit * ~3, capped)
# 54-87:  Pon tile type 0-33
# 88-121: Kan tile type 0-33 (ankan/minkan/kakan)
# 122-155: Riichi + discard tile type 0-33
# 156: Tsumo
# 157: Ron
# 158: Pass
# 159: Kyushukyuhai
DISCARD_OFFSET = 0       # 0-33
CHI_OFFSET = 34          # 34-54 (21 patterns: 7 per suit)
PON_OFFSET = 55          # 55-88
KAN_OFFSET = 89          # 89-122
RIICHI_OFFSET = 123      # 123-156
TSUMO_ID = 157
RON_ID = 158
PASS_ID = 159
KYUSHU_ID = 160
ACTION_SPACE_N = 161

# Observation channels (each 34x4):
# 0-3:   Own hand (count 1-4 one-hot)
# 4-7:   Own discards (4 channels for up to 4 of same type)
# 8-11:  Player 1 discards
# 12-15: Player 2 discards
# 16-19: Player 3 discards
# 20-23: Own melds
# 24-27: Player 1 melds
# 28-31: Player 2 melds
# 32-35: Player 3 melds
# 36-39: Dora indicators
# Total: 40 binary channels of shape (34, 4)
# Plus a flat feature vector for global info
OBS_CHANNELS = 40
OBS_GLOBAL_SIZE = 18  # scalar features


def _encode_tile_counts(counts, channels):
    """Encode tile counts as one-hot across channels.
    counts: array of shape (34,) with values 0-4
    channels: output array of shape (C, 34, 4) to fill, uses C=4
    """
    for t in range(NUM_TILE_TYPES):
        c = int(counts[t])
        for k in range(min(c, 4)):
            channels[k, t, k] = 1.0


def _encode_tile_list(tile_ids, channels):
    """Encode a list of tile_ids into channels."""
    type_counts = np.zeros(NUM_TILE_TYPES, dtype=np.int32)
    for tid in tile_ids:
        tt = mc.tile_type(tid)
        idx = min(int(type_counts[tt]), 3)
        channels[idx, tt, idx] = 1.0
        type_counts[tt] += 1


def _encode_melds(melds, channels):
    """Encode melds into channels."""
    for m in melds:
        tiles = m.get_tiles()
        for tid in tiles:
            tt = mc.tile_type(tid)
            for c in range(4):
                if channels[c, tt, 0] == 0.0:
                    channels[c, tt, :] = 0.0
                    channels[c, tt, 0] = 1.0
                    break


class MahjongEnv(gym.Env):
    """Multi-agent Mahjong environment with AEC-style turn-based interface.

    Observation space: Dict with 'obs' (spatial features) and 'action_mask'.
    Action space: Discrete(ACTION_SPACE_N) with action masking.
    """

    metadata = {"name": "mahjong-v0"}

    def __init__(self, seed=None):
        super().__init__()
        self._seed = seed
        self._game = mc.Game(seed) if seed is not None else mc.Game()

        self.action_space = spaces.Discrete(ACTION_SPACE_N)
        self.observation_space = spaces.Dict({
            "spatial": spaces.Box(0.0, 1.0,
                                  shape=(OBS_CHANNELS, NUM_TILE_TYPES, 4),
                                  dtype=np.float32),
            "global_features": spaces.Box(-1.0, 1.0,
                                          shape=(OBS_GLOBAL_SIZE,),
                                          dtype=np.float32),
            "action_mask": spaces.MultiBinary(ACTION_SPACE_N),
        })

        self._cumulative_rewards = np.zeros(4, dtype=np.float32)

    def reset(self, *, seed=None, options=None):
        if seed is not None:
            self._game = mc.Game(seed)
        self._game.reset()
        self._cumulative_rewards = np.zeros(4, dtype=np.float32)
        return self._get_obs(), self._get_info()

    def reset_with_wall(self, tiles, *, seed=None, options=None):
        """Reset environment with a fully customized wall.

        Parameters
        ----------
        tiles: Sequence[int]
            Length must be exactly NUM_TILES (136), and must be a permutation
            of 0..135 (each physical tile appears exactly once). The layout
            of the live wall / dead wall follows the engine's default:
            - Playable wall: tiles[0..121]
            - Dead wall:     tiles[122..135]
                - Dora indicators:    tiles[130], 128, 126, 124, 122
                - Uradora indicators: tiles[131], 129, 127, 125, 123
                - Rinshan tiles:      tiles[135], 134, 133, 132
        """
        if seed is not None:
            self._game = mc.Game(seed)
        # Let C++ side validate permutation and throw if invalid.
        self._game.reset_with_wall(list(tiles))
        self._cumulative_rewards = np.zeros(4, dtype=np.float32)
        return self._get_obs(), self._get_info()

    def step(self, action_id):
        action = self._decode_action(action_id)
        result = self._game.step(action)

        reward = 0.0
        terminated = False
        truncated = False

        if result.round_over:
            rr = result.round_result
            changes = rr.get_score_changes()
            cp = self._game.current_player()
            self._cumulative_rewards += changes.astype(np.float32)
            reward = float(changes[cp]) / 1000.0

        if result.game_over:
            terminated = True
            scores = self._game.get_scores().astype(np.float32)
            cp = self._game.current_player() if not self._game.is_game_over() else 0
            reward = float(scores[cp] - 25000) / 25000.0

        obs = self._get_obs()
        info = self._get_info()

        # Attach last round result / step result for clients that care about scoring details.
        if result.round_over:
            info["last_round_result"] = result.round_result
        else:
            info["last_round_result"] = None
        info["last_step_result"] = result

        return obs, reward, terminated, truncated, info

    def current_player(self):
        return self._game.current_player()

    def _get_obs(self):
        if self._game.is_game_over():
            return {
                "spatial": np.zeros((OBS_CHANNELS, NUM_TILE_TYPES, 4), dtype=np.float32),
                "global_features": np.zeros(OBS_GLOBAL_SIZE, dtype=np.float32),
                "action_mask": np.zeros(ACTION_SPACE_N, dtype=np.int8),
            }

        cp = self._game.current_player()
        player = self._game.get_player(cp)
        spatial = np.zeros((OBS_CHANNELS, NUM_TILE_TYPES, 4), dtype=np.float32)

        # Own hand
        hand_counts = player.get_hand_counts()
        _encode_tile_counts(hand_counts, spatial[0:4])

        # All 4 players' discards (rotated so current player is index 0)
        for i in range(4):
            pi = (cp + i) % 4
            p = self._game.get_player(pi)
            ch_start = 4 + i * 4
            _encode_tile_list(p.discards, spatial[ch_start:ch_start + 4])

        # All 4 players' melds
        for i in range(4):
            pi = (cp + i) % 4
            p = self._game.get_player(pi)
            ch_start = 20 + i * 4
            _encode_melds(p.melds, spatial[ch_start:ch_start + 4])

        # Dora indicators
        doras = self._game.get_dora_indicators()
        for idx, tid in enumerate(doras):
            if idx >= 4:
                break
            tt = mc.tile_type(tid)
            spatial[36 + idx, tt, 0] = 1.0

        # Global features
        gf = np.zeros(OBS_GLOBAL_SIZE, dtype=np.float32)
        gf[0] = self._game.round_wind() / 3.0
        gf[1] = player.seat_wind / 3.0
        gf[2] = self._game.get_wall_remaining() / 70.0
        gf[3] = self._game.honba() / 10.0
        gf[4] = self._game.riichi_sticks() / 4.0

        scores = self._game.get_scores().astype(np.float32)
        for i in range(4):
            pi = (cp + i) % 4
            gf[5 + i] = scores[pi] / 50000.0

        for i in range(4):
            pi = (cp + i) % 4
            p = self._game.get_player(pi)
            gf[9 + i] = 1.0 if p.riichi else 0.0

        gf[13] = self._game.turn_count() / 70.0

        is_draw_phase = (self._game.phase() == mc.Phase.AFTER_DRAW or
                         self._game.phase() == mc.Phase.AFTER_CHI_PON)
        gf[14] = 1.0 if is_draw_phase else 0.0

        drawn = player.drawn_tile()
        if drawn >= 0:
            gf[15] = mc.tile_type(drawn) / 33.0
        gf[16] = 1.0 if player.is_menzen() else 0.0
        gf[17] = len(player.melds) / 4.0

        # Action mask
        mask = self._get_action_mask()

        return {
            "spatial": spatial,
            "global_features": gf,
            "action_mask": mask,
        }

    def _get_action_mask(self):
        mask = np.zeros(ACTION_SPACE_N, dtype=np.int8)

        if self._game.is_game_over():
            return mask

        for action in self._game.legal_actions():
            aid = self._encode_action(action)
            if 0 <= aid < ACTION_SPACE_N:
                mask[aid] = 1

        return mask

    def _encode_action(self, action):
        """Convert C++ Action to integer action ID."""
        at = action.type
        if at == mc.ActionType.Discard:
            return DISCARD_OFFSET + mc.tile_type(action.tile)
        if at == mc.ActionType.Chi:
            seq_start = action.target
            suit = seq_start // 9
            num = seq_start % 9
            return CHI_OFFSET + suit * 7 + num
        if at == mc.ActionType.Pon:
            return PON_OFFSET + mc.tile_type(action.tile)
        if at in (mc.ActionType.Ankan, mc.ActionType.Minkan, mc.ActionType.Kakan):
            return KAN_OFFSET + action.target
        if at == mc.ActionType.Riichi:
            return RIICHI_OFFSET + mc.tile_type(action.tile)
        if at == mc.ActionType.Tsumo:
            return TSUMO_ID
        if at == mc.ActionType.Ron:
            return RON_ID
        if at == mc.ActionType.Pass:
            return PASS_ID
        if at == mc.ActionType.Kyushukyuhai:
            return KYUSHU_ID
        return PASS_ID

    def _decode_action(self, action_id):
        """Convert integer action ID to C++ Action.
        Finds the matching legal action from the game engine.
        """
        for action in self._game.legal_actions():
            if self._encode_action(action) == action_id:
                return action
        # Fallback to pass or first legal action
        actions = self._game.legal_actions()
        if actions:
            return actions[-1]
        a = mc.Action()
        a.type = mc.ActionType.Pass
        return a

    def _get_info(self):
        return {
            "current_player": self._game.current_player(),
            "round_wind": self._game.round_wind(),
            "round_number": self._game.round_number(),
            "honba": self._game.honba(),
            "scores": self._game.get_scores().tolist(),
            "phase": str(self._game.phase()),
        }

    def game(self):
        """Access underlying C++ game for advanced usage."""
        return self._game
