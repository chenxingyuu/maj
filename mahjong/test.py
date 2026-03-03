import torch
from loguru import logger

from mahjong.env import (
    MahjongEnv,
    DISCARD_OFFSET,
    CHI_OFFSET,
    PON_OFFSET,
    KAN_OFFSET,
    RIICHI_OFFSET,
    TSUMO_ID,
    RON_ID,
    PASS_ID,
    KYUSHU_ID,
    NUM_TILE_TYPES,
)
from mahjong.models import MahjongNetCNN


def tile_type_to_str(tile_type):
    if 0 <= tile_type <= 8:
        num = tile_type + 1
        return f"{num}万"
    if 9 <= tile_type <= 17:
        num = tile_type - 9 + 1
        return f"{num}筒"
    if 18 <= tile_type <= 26:
        num = tile_type - 18 + 1
        return f"{num}索"
    if 27 <= tile_type <= 30:
        winds = ["东", "南", "西", "北"]
        return winds[tile_type - 27]
    if 31 <= tile_type <= 33:
        dragons = ["白", "发", "中"]
        return dragons[tile_type - 31]
    return f"未知牌型({tile_type})"


def extract_hand_tile_types(obs):
    spatial = obs["spatial"]
    hand_channels = spatial[0:4]
    tiles = []
    for t in range(NUM_TILE_TYPES):
        count = 0
        for k in range(4):
            if hand_channels[k, t, k] > 0.5:
                count += 1
        if count > 0:
            tiles.extend([t] * count)
    return tiles


def decode_action_id(action_id):
    if DISCARD_OFFSET <= action_id < CHI_OFFSET:
        tile_type = action_id - DISCARD_OFFSET
        return f"打牌: {tile_type_to_str(tile_type)} (tile_type={tile_type})"
    if CHI_OFFSET <= action_id < PON_OFFSET:
        idx = action_id - CHI_OFFSET
        suit = idx // 7
        start = idx % 7
        return f"吃: 花色={suit}, 起点={start + 1}"
    if PON_OFFSET <= action_id < KAN_OFFSET:
        tile_type = action_id - PON_OFFSET
        return f"碰: {tile_type_to_str(tile_type)} (tile_type={tile_type})"
    if KAN_OFFSET <= action_id < RIICHI_OFFSET:
        target = action_id - KAN_OFFSET
        return f"杠: target={target}"
    if RIICHI_OFFSET <= action_id < TSUMO_ID:
        tile_type = action_id - RIICHI_OFFSET
        return f"立直并打牌: {tile_type_to_str(tile_type)} (tile_type={tile_type})"
    if action_id == TSUMO_ID:
        return "自摸"
    if action_id == RON_ID:
        return "荣和"
    if action_id == PASS_ID:
        return "过"
    if action_id == KYUSHU_ID:
        return "九种九牌流局"
    return f"未知动作: action_id={action_id}"


class ModelAgent:
    def __init__(self, model_path, device="cpu"):
        self._device = device
        self._model = MahjongNetCNN().to(self._device)
        state_dict = torch.load(model_path, map_location=self._device)
        self._model.load_state_dict(state_dict)
        self._model.eval()

    def act(self, obs):
        mask = obs["action_mask"]
        if mask[TSUMO_ID] > 0:
            return int(TSUMO_ID)
        if mask[RON_ID] > 0:
            return int(RON_ID)

        spatial = torch.tensor(
            obs["spatial"], dtype=torch.float32, device=self._device
        ).unsqueeze(0)
        global_features = torch.tensor(
            obs["global_features"], dtype=torch.float32, device=self._device
        ).unsqueeze(0)
        action_mask = torch.tensor(
            obs["action_mask"], dtype=torch.float32, device=self._device
        ).unsqueeze(0)

        with torch.no_grad():
            logits, _ = self._model(spatial, global_features, action_mask)

        action_id = int(logits.argmax(dim=-1).item())
        return action_id


def main():
    model_path = "checkpoints/best_model.pt"
    device = "cpu"

    env = MahjongEnv(seed=40)
    agent = ModelAgent(model_path=model_path, device=device)

    obs, info = env.reset()
    done = False
    step = 0
    while not done:
        current_player = env.current_player()
        action = agent.act(obs)
        desc = decode_action_id(action)
        hand_tiles = extract_hand_tile_types(obs)
        hand_str = "".join(tile_type_to_str(t) for t in hand_tiles)
        logger.info(
            f"step={step}, player={current_player}, 手牌={hand_str}, action_id={action}, desc={desc}"
        )
        obs, reward, terminated, truncated, info = env.step(action)
        done = terminated or truncated
        step += 1

    logger.info(f"最终点数: {info['scores']}")


if __name__ == "__main__":
    main()
