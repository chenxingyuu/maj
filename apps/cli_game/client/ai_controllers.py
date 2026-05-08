from typing import Dict, List

from mahjong.agents.rule_agent import RuleAgent


class AIControllers:
    def __init__(self, seats: List[int], base_seed=None):
        self._seat_to_agent: Dict[int, RuleAgent] = {}
        for i, seat in enumerate(seats):
            seed = None
            if base_seed is not None:
                seed = base_seed + i
            self._seat_to_agent[seat] = RuleAgent(seed=seed)

    def act(self, seat: int, obs) -> int:
        agent = self._seat_to_agent.get(seat)
        if agent is None:
            # Default: pick randomly using a fresh RuleAgent
            agent = RuleAgent()
            self._seat_to_agent[seat] = agent
        return agent.act(obs)

    def reset(self) -> None:
        for agent in self._seat_to_agent.values():
            agent.reset()
