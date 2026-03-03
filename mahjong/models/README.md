# `mahjong.models` 模型说明

本目录下定义了用于麻将强化学习的策略‑价值网络（policy‑value network）实现，并通过 `create_model` 工厂方法统一创建。

目前内置的模型如下：

- `cnn`：`MahjongNetCNN`，基于 2D CNN 的基线模型（与顶层 README 中的 `MahjongNet` 结构一致）；
- `transformer`：`MahjongNetTransformer`，使用轻量级 Transformer 对每种牌进行序列建模的模型。

所有模型都遵循相同的接口约定，方便在训练脚本中互换：

- 前向函数签名：

  ```python
  def forward(
      self,
      spatial: torch.Tensor,
      global_feat: torch.Tensor,
      action_mask: torch.Tensor | None = None,
  ) -> tuple[torch.Tensor, torch.Tensor]:
      ...
  ```

- 输入张量的语义与形状：
  - `spatial`：局面平面编码，形状为 `(B, OBS_CHANNELS, 34, 4)`；
  - `global_feat`：全局特征向量，形状为 `(B, OBS_GLOBAL_SIZE)`；
  - `action_mask`：动作掩码，形状为 `(B, ACTION_SPACE_N)` 或 `(B, ACTION_SPACE_N,)`，1 表示该动作在当前时刻合法，0 表示非法。
- 输出：
  - `logits`：未归一化策略输出，形状为 `(B, ACTION_SPACE_N)`；
  - `value`：状态价值 \(V(s)\)，形状为 `(B,)`。

## 模型注册与创建

`__init__.py` 中维护了一个简单的注册表，用字符串名字映射到具体的模型类：

```python
from .cnn_baseline import MahjongNetCNN
from .transformer import MahjongNetTransformer


MODEL_REGISTRY: dict[str, type] = {
    "cnn": MahjongNetCNN,
    "transformer": MahjongNetTransformer,
}
```

通过工厂方法可以方便地按名称创建模型，并传入额外的构造参数：

```python
from mahjong.models import create_model

model = create_model(
    name="cnn",              # 或 "transformer"
    spatial_channels=40,     # 默认为 mahjong.env.OBS_CHANNELS
    global_size=18,          # 默认为 mahjong.env.OBS_GLOBAL_SIZE
    action_size=161,         # 默认为 mahjong.env.ACTION_SPACE_N
    hidden=256,              # 隐藏层宽度
)
```

> 注意：如果传入未知的 `name`，工厂函数会抛出 `ValueError` 并列出可用的模型名。

---

## `MahjongNetCNN`（键名：`"cnn"`）

- **文件位置**：`cnn_baseline.py`
- **类名**：`MahjongNetCNN`
- **类型**：卷积神经网络（CNN）基线模型
- **典型用途**：作为简单、稳定的基线模型进行初始实验或对比试验。

### 网络结构概览

- **空间编码器 `spatial_encoder`**：
  - 两层 `Conv2d(spatial_channels, 64, kernel_size=(3, 1), padding=(1, 0))` + ReLU；
  - `Flatten()` 展平为一维向量；
  - `Linear(64 * NUM_TILE_TYPES * 4, hidden)` + ReLU；
  - 负责从 `(C, 34, 4)` 的局面平面中抽取特征。
- **全局特征编码器 `global_encoder`**：
  - `Linear(global_size, 64)` + ReLU，将全局信息压缩为 64 维。
- **共享干路 `shared`**：
  - 将空间特征（`hidden` 维）与全局特征（64 维）拼接后，再经过 `Linear(hidden + 64, hidden)` + ReLU。
- **策略头 `policy_head`**：
  - `Linear(hidden, action_size)` 输出每个动作的 logits；
  - 前向时若提供 `action_mask`，会对非法动作位置填充 `-inf`，以便后续 softmax / 采样时屏蔽非法动作。
- **价值头 `value_head`**：
  - `Linear(hidden, 1)` 输出标量状态价值，最后在前向函数中通过 `squeeze(-1)` 得到形状为 `(B,)` 的向量。

### 典型使用示例

```python
import torch
from mahjong.models import MahjongNetCNN
from mahjong.env import OBS_CHANNELS, OBS_GLOBAL_SIZE, ACTION_SPACE_N

batch_size = 8
spatial = torch.zeros(batch_size, OBS_CHANNELS, 34, 4)
global_feat = torch.zeros(batch_size, OBS_GLOBAL_SIZE)
action_mask = torch.ones(batch_size, ACTION_SPACE_N)

model = MahjongNetCNN()
logits, value = model(spatial, global_feat, action_mask=action_mask)
```

---

## `MahjongNetTransformer`（键名：`"transformer"`）

- **文件位置**：`transformer.py`
- **类名**：`MahjongNetTransformer`
- **类型**：基于 Transformer 的策略‑价值网络
- **典型用途**：当希望模型更细致地建模 34 种牌之间的顺序 / 组合关系时，可以尝试此模型。

### 核心设计思路

- 将 `spatial` 观测按牌种拆分为长度为 34 的“牌序列”，每个位置代表一种牌；
- 对每种牌汇总其在 4 个位置（4 列）上的特征，得到每个牌种的嵌入向量；
- 使用 Transformer Encoder 在 34 个牌种之间进行自注意力建模；
- 将 Transformer 输出在牌种维度上做平均池化，得到整手牌局的空间特征。

### 网络结构细节

- **牌面嵌入与位置编码**
  - `self._tile_feature_dim = spatial_channels * 4`；
  - `tile_embed: Linear(self._tile_feature_dim, transformer_dim)`：
    - 先将 `(B, C, 34, 4)` reshape / permute 为 `(B, 34, C * 4)`；
    - 线性投影到 `transformer_dim` 维度；
  - `pos_embed: Embedding(NUM_TILE_TYPES, transformer_dim)`：
    - 对 34 种牌分别使用可学习的位置嵌入；
    - 在前向时将其加到 token 嵌入上。

- **Transformer 编码器 `spatial_encoder`**
  - 使用 `nn.TransformerEncoderLayer` 堆叠：
    - `d_model=transformer_dim`；
    - `nhead=transformer_heads`；
    - `dim_feedforward=transformer_dim * 2`；
    - `batch_first=True`；
  - 通过 `nn.TransformerEncoder` 堆叠 `transformer_layers` 层；
  - 输出形状为 `(B, 34, transformer_dim)`，随后在牌种维度上取平均得到 `(B, transformer_dim)`。

- **全局特征编码器与头部**
  - `global_encoder`：`Linear(global_size, 64)` + ReLU；
  - 将 Transformer 输出与全局特征拼接，送入：
    - `shared: Linear(transformer_dim + 64, hidden)` + ReLU；
    - `policy_head: Linear(hidden, action_size)`；
    - `value_head: Linear(hidden, 1)`（输出后同样做 `squeeze(-1)`）。
  - `action_mask` 逻辑与 CNN 模型保持一致。

### 典型使用示例

```python
import torch
from mahjong.models import MahjongNetTransformer
from mahjong.env import OBS_CHANNELS, OBS_GLOBAL_SIZE, ACTION_SPACE_N, NUM_TILE_TYPES

batch_size = 8
spatial = torch.zeros(batch_size, OBS_CHANNELS, NUM_TILE_TYPES, 4)
global_feat = torch.zeros(batch_size, OBS_GLOBAL_SIZE)
action_mask = torch.ones(batch_size, ACTION_SPACE_N)

model = MahjongNetTransformer(
    hidden=256,
    transformer_dim=128,
    transformer_heads=4,
    transformer_layers=2,
)
logits, value = model(spatial, global_feat, action_mask=action_mask)
```

---

## 在训练脚本中的集成建议

- 在 `mahjong.train` 或你自己的训练脚本中，只依赖 `create_model` 和字符串名字，而不要直接依赖具体类名：

  ```python
  from mahjong.models import create_model

  model = create_model(name="transformer")  # 或 "cnn"
  ```

- 这样在实验时只需要改一个配置（如命令行参数或 YAML 配置）即可在不同模型之间切换。
- 如果你实现了新的模型类，建议：
  1. 在对应的 `*.py` 文件中实现类，并保证前向接口与现有模型一致；
  2. 在 `__init__.py` 的 `MODEL_REGISTRY` 中注册一个新的字符串键名；
  3. 在本 `README.md` 中为新模型补充一小节文档，说明其结构、适用场景与主要超参数。

