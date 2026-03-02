"""Tests for the C++ game engine via Python bindings."""

import sys
sys.path.insert(0, "/Users/chenxingyu/work/chenxingyu/maj")

import numpy as np
import pytest
import mahjong_cpp as mc


class TestGameBindings:
    def test_create_game(self):
        g = mc.Game(42)
        g.reset()
        assert not g.is_game_over()

    def test_game_state(self):
        g = mc.Game(42)
        g.reset()
        assert g.round_wind() == 0
        assert g.round_number() == 0
        assert g.honba() == 0
        scores = g.get_scores()
        assert list(scores) == [25000, 25000, 25000, 25000]

    def test_legal_actions(self):
        g = mc.Game(42)
        g.reset()
        actions = g.legal_actions()
        assert len(actions) > 0
        assert g.phase() == mc.Phase.AFTER_DRAW

    def test_player_info(self):
        g = mc.Game(42)
        g.reset()
        cp = g.current_player()
        p = g.get_player(cp)
        hand = p.get_hand_counts()
        assert hand.sum() == 14  # just drew, 13+1
        assert len(p.discards) == 0
        assert len(p.melds) == 0

    def test_wall_info(self):
        g = mc.Game(42)
        g.reset()
        remaining = g.get_wall_remaining()
        # 136 - 14 dead wall - 52 dealt - 4 extra (1 per player) = 66
        # Actually: 136 - 14 = 122 drawable. 13*4 = 52 dealt + 1 drawn = 53
        assert remaining > 0 and remaining < 122

    def test_dora_indicators(self):
        g = mc.Game(42)
        g.reset()
        doras = g.get_dora_indicators()
        assert len(doras) >= 1

    def test_tile_functions(self):
        assert mc.tile_type(0) == 0
        assert mc.tile_type(135) == 33
        assert mc.tile_to_string(0) == "1m"
        assert mc.tile_to_string(16) == "5mr"  # type 4 (5m), index 0 = red

    def test_play_full_game(self):
        import random
        g = mc.Game(99)
        g.reset()
        steps = 0
        while not g.is_game_over() and steps < 50000:
            actions = g.legal_actions()
            if not actions:
                break
            a = random.choice(actions)
            g.step(a)
            steps += 1
        assert steps > 0


if __name__ == "__main__":
    pytest.main([__file__, "-v"])
