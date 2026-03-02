import typing as _t

from .cnn_baseline import MahjongNetCNN
from .transformer import MahjongNetTransformer


MODEL_REGISTRY: dict[str, type] = {
    "cnn": MahjongNetCNN,
    "transformer": MahjongNetTransformer,
}


def create_model(name: str = "cnn", **kwargs) -> _t.Any:
    """Factory to create a Mahjong model by name."""
    cls = MODEL_REGISTRY.get(name)
    if cls is None:
        raise ValueError(f"Unknown model type: {name}. Available: {list(MODEL_REGISTRY.keys())}")
    return cls(**kwargs)


__all__ = [
    "MahjongNetCNN",
    "MahjongNetTransformer",
    "create_model",
]

