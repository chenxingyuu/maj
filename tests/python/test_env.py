"""Tests for the Gymnasium Mahjong environment."""

import numpy as np
import pytest

import sys
sys.path.insert(0, "/Users/chenxingyu/work/chenxingyu/maj")

from mahjong.env import MahjongEnv, ACTION_SPACE_N, OBS_CHANNELS, NUM_TILE_TYPES, OBS_GLOBAL_SIZE
from mahjong.agents.random_agent import RandomAgent
from mahjong.agents.rule_agent import RuleAgent


class TestMahjongEnv:
    def test_reset(self):
        env = MahjongEnv(seed=42)
        obs, info = env.reset()
        assert "spatial" in obs
        assert "global_features" in obs
        assert "action_mask" in obs
        assert obs["spatial"].shape == (OBS_CHANNELS, NUM_TILE_TYPES, 4)
        assert obs["global_features"].shape == (OBS_GLOBAL_SIZE,)
        assert obs["action_mask"].shape == (ACTION_SPACE_N,)
        assert np.any(obs["action_mask"] > 0)

    def test_step(self):
        env = MahjongEnv(seed=42)
        obs, info = env.reset()
        mask = obs["action_mask"]
        legal = np.where(mask > 0)[0]
        assert len(legal) > 0

        action = legal[0]
        obs2, reward, term, trunc, info2 = env.step(int(action))
        assert obs2["spatial"].shape == (OBS_CHANNELS, NUM_TILE_TYPES, 4)

    def test_random_game(self):
        env = MahjongEnv(seed=42)
        agent = RandomAgent(seed=0)
        obs, info = env.reset()
        steps = 0
        done = False
        while not done and steps < 10000:
            action = agent.act(obs)
            obs, reward, term, trunc, info = env.step(action)
            done = term or trunc
            steps += 1
        assert steps > 0

    def test_rule_agent_game(self):
        env = MahjongEnv(seed=42)
        agent = RuleAgent(seed=0)
        obs, info = env.reset()
        steps = 0
        done = False
        while not done and steps < 10000:
            action = agent.act(obs)
            obs, reward, term, trunc, info = env.step(action)
            done = term or trunc
            steps += 1
        assert steps > 0

    def test_action_mask_validity(self):
        env = MahjongEnv(seed=42)
        obs, _ = env.reset()
        for _ in range(100):
            mask = obs["action_mask"]
            legal = np.where(mask > 0)[0]
            if len(legal) == 0:
                break
            action = int(legal[0])
            obs, reward, term, trunc, _ = env.step(action)
            if term or trunc:
                break

    def test_multiple_games(self):
        for seed in range(5):
            env = MahjongEnv(seed=seed)
            agent = RandomAgent(seed=seed)
            obs, _ = env.reset()
            steps = 0
            done = False
            while not done and steps < 20000:
                action = agent.act(obs)
                obs, reward, term, trunc, _ = env.step(action)
                done = term or trunc
                steps += 1
            assert steps > 0


class TestAgents:
    def test_random_agent(self):
        agent = RandomAgent(seed=0)
        mask = np.zeros(ACTION_SPACE_N, dtype=np.int8)
        mask[0] = 1
        mask[5] = 1
        mask[10] = 1
        obs = {"action_mask": mask}
        action = agent.act(obs)
        assert action in [0, 5, 10]

    def test_rule_agent_prefers_win(self):
        agent = RuleAgent(seed=0)
        mask = np.zeros(ACTION_SPACE_N, dtype=np.int8)
        mask[157] = 1  # Tsumo
        mask[0] = 1    # Discard
        obs = {"action_mask": mask}
        action = agent.act(obs)
        assert action == 157  # Should pick Tsumo


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
