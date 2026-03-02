"""Self-play training pipeline for Mahjong RL."""

import argparse
import time
from pathlib import Path

import numpy as np
import torch
import torch.nn as nn
from torch.distributions import Categorical

from mahjong.env import MahjongEnv, ACTION_SPACE_N, OBS_CHANNELS, NUM_TILE_TYPES, OBS_GLOBAL_SIZE
from mahjong.agents.random_agent import RandomAgent
from mahjong.agents.rule_agent import RuleAgent


class MahjongNet(nn.Module):
    """Policy-value network for Mahjong, with a lightweight Transformer over tile sequence."""

    def __init__(
        self,
        spatial_channels=OBS_CHANNELS,
        global_size=OBS_GLOBAL_SIZE,
        action_size=ACTION_SPACE_N,
        hidden=256,
        transformer_dim=128,
        transformer_heads=4,
        transformer_layers=2,
    ):
        super().__init__()

        # 将 (C, 34, 4) 视作长度为 34 的“牌序列”，每个 token 的特征维为 C*4，
        # 先线性映射到 transformer_dim，再加上按牌种索引的 position embedding。
        self._spatial_channels = spatial_channels
        self._tile_feature_dim = spatial_channels * 4
        self._transformer_dim = transformer_dim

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

    def forward(self, spatial, global_feat, action_mask=None):
        # spatial: (B, C, 34, 4)
        batch_size = spatial.shape[0]

        # 重新排列为 (B, 34, C * 4)，每个牌种一个 token
        x = spatial.view(batch_size, self._spatial_channels, NUM_TILE_TYPES, 4)
        x = x.permute(0, 2, 1, 3).contiguous()  # (B, 34, C, 4)
        x = x.view(batch_size, NUM_TILE_TYPES, self._tile_feature_dim)

        # token embedding + position embedding
        x = self.tile_embed(x)  # (B, 34, transformer_dim)
        pos_ids = torch.arange(NUM_TILE_TYPES, device=spatial.device).unsqueeze(0).expand(
            batch_size, NUM_TILE_TYPES
        )
        x = x + self.pos_embed(pos_ids)

        # 轻量级 Transformer 编码
        x = self.spatial_encoder(x)  # (B, 34, transformer_dim)
        # 简单地对 34 个 token 做平均池化，得到局面表示
        s = x.mean(dim=1)  # (B, transformer_dim)

        g = self.global_encoder(global_feat)
        h = self.shared(torch.cat([s, g], dim=-1))
        logits = self.policy_head(h)

        if action_mask is not None:
            logits = logits.masked_fill(action_mask == 0, float("-inf"))

        value = self.value_head(h).squeeze(-1)
        return logits, value


class PPOBuffer:
    """Simple PPO rollout buffer."""

    def __init__(self, max_size=4096):
        self.spatial = []
        self.global_feat = []
        self.actions = []
        self.rewards = []
        self.values = []
        self.log_probs = []
        self.dones = []
        self.masks = []
        self.max_size = max_size

    def add(self, spatial, global_feat, action, reward, value, log_prob, done, mask):
        self.spatial.append(spatial)
        self.global_feat.append(global_feat)
        self.actions.append(action)
        self.rewards.append(reward)
        self.values.append(value)
        self.log_probs.append(log_prob)
        self.dones.append(done)
        self.masks.append(mask)

    def is_full(self):
        return len(self.actions) >= self.max_size

    def compute_returns(self, gamma=0.99, lam=0.95):
        """Compute GAE-Lambda returns."""
        n = len(self.rewards)
        returns = np.zeros(n, dtype=np.float32)
        advantages = np.zeros(n, dtype=np.float32)
        last_gae = 0.0
        for t in reversed(range(n)):
            if t == n - 1:
                next_value = 0.0
            else:
                next_value = self.values[t + 1]
            delta = self.rewards[t] + gamma * next_value * (1 - self.dones[t]) - self.values[t]
            last_gae = delta + gamma * lam * (1 - self.dones[t]) * last_gae
            advantages[t] = last_gae
        returns = advantages + np.array(self.values, dtype=np.float32)
        return returns, advantages

    def get_tensors(self, device="cpu"):
        returns, advantages = self.compute_returns()
        advantages = (advantages - advantages.mean()) / (advantages.std() + 1e-8)
        return {
            "spatial": torch.tensor(np.array(self.spatial), dtype=torch.float32, device=device),
            "global_feat": torch.tensor(np.array(self.global_feat), dtype=torch.float32, device=device),
            "actions": torch.tensor(self.actions, dtype=torch.long, device=device),
            "returns": torch.tensor(returns, dtype=torch.float32, device=device),
            "advantages": torch.tensor(advantages, dtype=torch.float32, device=device),
            "old_log_probs": torch.tensor(self.log_probs, dtype=torch.float32, device=device),
            "masks": torch.tensor(np.array(self.masks), dtype=torch.float32, device=device),
        }

    def clear(self):
        self.spatial.clear()
        self.global_feat.clear()
        self.actions.clear()
        self.rewards.clear()
        self.values.clear()
        self.log_probs.clear()
        self.dones.clear()
        self.masks.clear()


def self_play_collect(env, model, buffer, opponents, device="cpu"):
    """Collect a full game of self-play data."""
    obs, info = env.reset()
    model.eval()

    done = False
    while not done and not buffer.is_full():
        cp = env.current_player()
        mask = obs["action_mask"]

        if cp == 0:
            spatial_t = torch.tensor(obs["spatial"], dtype=torch.float32, device=device).unsqueeze(0)
            gf_t = torch.tensor(obs["global_features"], dtype=torch.float32, device=device).unsqueeze(0)
            mask_t = torch.tensor(mask, dtype=torch.float32, device=device).unsqueeze(0)

            with torch.no_grad():
                logits, value = model(spatial_t, gf_t, mask_t)
                dist = Categorical(logits=logits)
                action = dist.sample()
                log_prob = dist.log_prob(action)

            action_id = action.item()
            obs_next, reward, terminated, truncated, info = env.step(action_id)

            buffer.add(
                obs["spatial"], obs["global_features"],
                action_id, reward, value.item(), log_prob.item(),
                float(terminated or truncated), mask,
            )

            obs = obs_next
            done = terminated or truncated
        else:
            agent = opponents[cp - 1]
            action_id = agent.act(obs)
            obs, reward, terminated, truncated, info = env.step(action_id)
            done = terminated or truncated


def ppo_update(model, optimizer, buffer, epochs=4, clip_eps=0.2, vf_coef=0.5,
               ent_coef=0.01, device="cpu"):
    """PPO policy gradient update."""
    data = buffer.get_tensors(device)
    n = data["actions"].shape[0]
    if n == 0:
        return {}

    model.train()
    total_loss_sum = 0.0
    policy_loss_sum = 0.0
    value_loss_sum = 0.0
    entropy_sum = 0.0
    updates = 0

    batch_size = min(256, n)

    for _ in range(epochs):
        indices = torch.randperm(n, device=device)
        for start in range(0, n, batch_size):
            end = min(start + batch_size, n)
            idx = indices[start:end]

            logits, values = model(data["spatial"][idx], data["global_feat"][idx],
                                   data["masks"][idx])
            dist = Categorical(logits=logits)
            log_probs = dist.log_prob(data["actions"][idx])
            entropy = dist.entropy().mean()

            ratio = torch.exp(log_probs - data["old_log_probs"][idx])
            adv = data["advantages"][idx]

            surr1 = ratio * adv
            surr2 = torch.clamp(ratio, 1 - clip_eps, 1 + clip_eps) * adv
            policy_loss = -torch.min(surr1, surr2).mean()

            value_loss = ((values - data["returns"][idx]) ** 2).mean()

            loss = policy_loss + vf_coef * value_loss - ent_coef * entropy

            optimizer.zero_grad()
            loss.backward()
            nn.utils.clip_grad_norm_(model.parameters(), 0.5)
            optimizer.step()

            total_loss_sum += loss.item()
            policy_loss_sum += policy_loss.item()
            value_loss_sum += value_loss.item()
            entropy_sum += entropy.item()
            updates += 1

    return {
        "loss": total_loss_sum / max(updates, 1),
        "policy_loss": policy_loss_sum / max(updates, 1),
        "value_loss": value_loss_sum / max(updates, 1),
        "entropy": entropy_sum / max(updates, 1),
    }


def evaluate(env, model, opponents, n_games=20, device="cpu"):
    """Evaluate model against opponents."""
    model.eval()
    total_reward = 0.0
    wins = 0

    for seed in range(n_games):
        obs, info = env.reset(seed=seed + 10000)
        done = False
        game_reward = 0.0

        while not done:
            cp = env.current_player()
            mask = obs["action_mask"]

            if cp == 0:
                spatial_t = torch.tensor(obs["spatial"], dtype=torch.float32, device=device).unsqueeze(0)
                gf_t = torch.tensor(obs["global_features"], dtype=torch.float32, device=device).unsqueeze(0)
                mask_t = torch.tensor(mask, dtype=torch.float32, device=device).unsqueeze(0)
                with torch.no_grad():
                    logits, _ = model(spatial_t, gf_t, mask_t)
                action_id = logits.argmax(dim=-1).item()
            else:
                action_id = opponents[cp - 1].act(obs)

            obs, reward, terminated, truncated, info = env.step(action_id)
            if cp == 0:
                game_reward += reward
            done = terminated or truncated

        total_reward += game_reward
        scores = info.get("scores", [25000] * 4)
        if scores[0] == max(scores):
            wins += 1

    return {
        "avg_reward": total_reward / n_games,
        "win_rate": wins / n_games,
    }


def main():
    parser = argparse.ArgumentParser(description="Train Mahjong RL agent")
    parser.add_argument("--iterations", type=int, default=1000)
    parser.add_argument("--games-per-iter", type=int, default=10)
    parser.add_argument("--buffer-size", type=int, default=4096)
    parser.add_argument("--lr", type=float, default=3e-4)
    parser.add_argument("--eval-interval", type=int, default=50)
    parser.add_argument("--eval-games", type=int, default=20)
    parser.add_argument("--save-dir", type=str, default="checkpoints")
    parser.add_argument("--device", type=str, default="cpu")
    args = parser.parse_args()

    device = args.device
    if device == "auto":
        device = "mps" if torch.backends.mps.is_available() else "cpu"

    env = MahjongEnv()
    model = MahjongNet().to(device)
    optimizer = torch.optim.Adam(model.parameters(), lr=args.lr)

    opponents = [RuleAgent(seed=i) for i in range(3)]

    save_dir = Path(args.save_dir)
    save_dir.mkdir(parents=True, exist_ok=True)

    print(f"Training on device: {device}")
    print(f"Model parameters: {sum(p.numel() for p in model.parameters()):,}")

    best_win_rate = 0.0

    for iteration in range(args.iterations):
        t0 = time.time()
        buffer = PPOBuffer(max_size=args.buffer_size)

        for _ in range(args.games_per_iter):
            if buffer.is_full():
                break
            self_play_collect(env, model, buffer, opponents, device)

        stats = ppo_update(model, optimizer, buffer, device=device)
        elapsed = time.time() - t0

        if (iteration + 1) % 10 == 0:
            print(f"Iter {iteration + 1:4d} | "
                  f"samples={len(buffer.actions):5d} | "
                  f"loss={stats.get('loss', 0):.4f} | "
                  f"entropy={stats.get('entropy', 0):.4f} | "
                  f"time={elapsed:.1f}s")

        if (iteration + 1) % args.eval_interval == 0:
            eval_result = evaluate(env, model, opponents, n_games=args.eval_games, device=device)
            print(f"  EVAL: avg_reward={eval_result['avg_reward']:.4f} | "
                  f"win_rate={eval_result['win_rate']:.2%}")

            if eval_result["win_rate"] > best_win_rate:
                best_win_rate = eval_result["win_rate"]
                torch.save(model.state_dict(), save_dir / "best_model.pt")
                print(f"  New best model saved (win_rate={best_win_rate:.2%})")

        if (iteration + 1) % 100 == 0:
            torch.save({
                "iteration": iteration + 1,
                "model_state_dict": model.state_dict(),
                "optimizer_state_dict": optimizer.state_dict(),
            }, save_dir / f"checkpoint_{iteration + 1}.pt")

    print("Training complete!")
    torch.save(model.state_dict(), save_dir / "final_model.pt")


if __name__ == "__main__":
    main()
