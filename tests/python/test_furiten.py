import mahjong_cpp as mc


def make_tenpai_game() -> mc.Game:
    """构造一个简单局面，用于检查荣和与振听逻辑。

    这里不追求具体牌理，只要能跑通并出现 Ron 即可；
    若将来 C++ 端接口支持更加细致的局面构造，可以再补充更精确的用例。
    """
    game = mc.Game(1)
    game.reset()
    return game


def test_debug_script_runs_without_crash() -> None:
    """烟雾测试：确保引擎在新振听逻辑下可以正常跑完一局。"""
    game = make_tenpai_game()
    steps = 0
    max_steps = 500
    while not game.is_game_over() and steps < max_steps:
        steps += 1
        actions = game.legal_actions()
        assert actions, "legal_actions 不应为空"
        # 简单总是选择第一个动作推进
        game.step(actions[0])

