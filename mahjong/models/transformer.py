import torch
import torch.nn as nn

from mahjong.env import ACTION_SPACE_N, OBS_CHANNELS, NUM_TILE_TYPES, OBS_GLOBAL_SIZE


class MahjongNetTransformer(nn.Module):
    """轻量级 Transformer 版策略-价值网络，用于麻将。"""

    def __init__(
        self,
        spatial_channels: int = OBS_CHANNELS,
        global_size: int = OBS_GLOBAL_SIZE,
        action_size: int = ACTION_SPACE_N,
        hidden: int = 256,
        transformer_dim: int = 128,
        transformer_heads: int = 4,
        transformer_layers: int = 2,
    ) -> None:
        super().__init__()

        self._spatial_channels = spatial_channels
        self._tile_feature_dim = spatial_channels * 4
        self._transformer_dim = transformer_dim

        # (C, 34, 4) -> (34, transformer_dim)
        self.tile_embed = nn.Linear(self._tile_feature_dim, transformer_dim)
        self.pos_embed = nn.Embedding(NUM_TILE_TYPES, transformer_dim)

        encoder_layer = nn.TransformerEncoderLayer(
            d_model=transformer_dim,
            nhead=transformer_heads,
            dim_feedforward=transformer_dim * 2,
            batch_first=True,
        )
        self.spatial_encoder = nn.TransformerEncoder(
            encoder_layer,
            num_layers=transformer_layers,
        )

        self.global_encoder = nn.Sequential(
            nn.Linear(global_size, 64),
            nn.ReLU(),
        )
        self.shared = nn.Sequential(
            nn.Linear(transformer_dim + 64, hidden),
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
        batch_size = spatial.shape[0]

        # -> (B, 34, C * 4)
        x = spatial.view(batch_size, self._spatial_channels, NUM_TILE_TYPES, 4)
        x = x.permute(0, 2, 1, 3).contiguous()
        x = x.view(batch_size, NUM_TILE_TYPES, self._tile_feature_dim)

        # token + position embedding
        x = self.tile_embed(x)
        pos_ids = torch.arange(NUM_TILE_TYPES, device=spatial.device).unsqueeze(0).expand(
            batch_size, NUM_TILE_TYPES
        )
        x = x + self.pos_embed(pos_ids)

        # Transformer 编码
        x = self.spatial_encoder(x)  # (B, 34, transformer_dim)
        s = x.mean(dim=1)  # (B, transformer_dim)

        g = self.global_encoder(global_feat)
        h = self.shared(torch.cat([s, g], dim=-1))
        logits = self.policy_head(h)

        if action_mask is not None:
            logits = logits.masked_fill(action_mask == 0, float("-inf"))

        value = self.value_head(h).squeeze(-1)
        return logits, value

