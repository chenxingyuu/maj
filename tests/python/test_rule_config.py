import numpy as np

from mahjong.env import MahjongEnv, ACTION_SPACE_N
from mahjong.agents.random_agent import RandomAgent
import mahjong_cpp as mc


def test_starting_points_custom() -> None:
    cfg = mc.RuleConfig()
    cfg.starting_points = 32000
    env = MahjongEnv(seed=42, rule_config=cfg)
    obs, info = env.reset()
    assert info["scores"] == [32000, 32000, 32000, 32000]


def test_round_wind_limit_end_game() -> None:
    cfg = mc.RuleConfig()
    cfg.round_wind_limit = 1
    env = MahjongEnv(seed=42, rule_config=cfg)
    agent = RandomAgent(seed=0)

    obs, _ = env.reset()
    done = False
    steps = 0
    max_steps = 200000
    while not done and steps < max_steps:
        action = agent.act(obs)
        obs, reward, terminated, truncated, info = env.step(action)
        done = terminated or truncated
        steps += 1

    assert done, "game did not finish within max_steps"
    assert terminated
    assert info["round_wind"] >= cfg.round_wind_limit


def test_red_dora_switch() -> None:
    cfg = mc.RuleConfig()
    cfg.num_red_man = 0
    env = MahjongEnv(seed=42, rule_config=cfg)
    env.reset()
    g = env.game()

    # tile_id=16 is 5m index 0 (traditional red 5m).
    assert g.is_red_dora(16) is False

    cfg2 = mc.RuleConfig()
    cfg2.num_red_man = 1
    env2 = MahjongEnv(seed=42, rule_config=cfg2)
    env2.reset()
    g2 = env2.game()
    assert g2.is_red_dora(16) is True

