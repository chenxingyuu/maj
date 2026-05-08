from typing import List


TILE_LABELS: List[str] = [
    # Manzu 0-8 (🀇..🀏)
    "🀇",
    "🀈",
    "🀉",
    "🀊",
    "🀋",
    "🀌",
    "🀍",
    "🀎",
    "🀏",
    # Pinzu 9-17 (🀙..🀡)
    "🀙",
    "🀚",
    "🀛",
    "🀜",
    "🀝",
    "🀞",
    "🀟",
    "🀠",
    "🀡",
    # Souzu 18-26 (🀐..🀘)
    "🀐",
    "🀑",
    "🀒",
    "🀓",
    "🀔",
    "🀕",
    "🀖",
    "🀗",
    "🀘",
    # Honors 27-33
    "🀀",  # east
    "🀁",  # south
    "🀂",  # west
    "🀃",  # north
    "🀆",  # haku
    "🀅",  # hatsu
    "🀄",  # chun
]


def tile_label(tile_type: int) -> str:
    if 0 <= tile_type < len(TILE_LABELS):
        return TILE_LABELS[tile_type]
    return f"{tile_type}"


def hand_from_counts(counts) -> str:
    """Convert 34-length counts array into a compact hand string."""
    parts: List[str] = []
    for t, c in enumerate(counts):
        if c <= 0:
            continue
        parts.extend([tile_label(t)] * int(c))
    return " ".join(parts)
