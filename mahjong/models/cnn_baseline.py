import torch
import torch.nn as nn

from mahjong.env import ACTION_SPACE_N, OBS_CHANNELS, NUM_TILE_TYPES, OBS_GLOBAL_SIZE


class MahjongNetCNN(nn.Module):
    """原始 CNN 版策略-价值网络，用于麻将。"""

    def __init__(
        self,
        spatial_channels: int = OBS_CHANNELS,
        global_size: int = OBS_GLOBAL_SIZE,
        action_size: int = ACTION_SPACE_N,
        hidden: int = 256,
    ) -> None:
        super().__init__()
        self.spatial_encoder = nn.Sequential(
            nn.Conv2d(spatial_channels, 64, kernel_size=(3, 1), padding=(1, 0)),
            nn.ReLU(),
            nn.Conv2d(64, 64, kernel_size=(3, 1), padding=(1, 0)),
            nn.ReLU(),
            nn.Flatten(),
            nn.Linear(64 * NUM_TILE_TYPES * 4, hidden),
            nn.ReLU(),
        )
        self.global_encoder = nn.Sequential(
            nn.Linear(global_size, 64),
            nn.ReLU(),
        )
        self.shared = nn.Sequential(
            nn.Linear(hidden + 64, hidden),
            nn.ReLU(),
        )
        self.policy_head = nn.Linear(hidden, action_size)
        self.value_head = nn.Linear(hidden, 1)

    def forward(
        self,
        spatial: torch.Tensor,
        global_feat: torch.Tensor,
        action_mask: torch.Tensor | None = None,
    ) -> tuple[torch.Tensor, torch.Tensor]:
        # spatial: (B, C, 34, 4)
        s = self.spatial_encoder(spatial)
        g = self.global_encoder(global_feat)
        h = self.shared(torch.cat([s, g], dim=-1))
        logits = self.policy_head(h)

        if action_mask is not None:
            logits = logits.masked_fill(action_mask == 0, float("-inf"))

        value = self.value_head(h).squeeze(-1)
        return logits, value

