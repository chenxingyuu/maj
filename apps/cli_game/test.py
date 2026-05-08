from pathlib import Path


def write_wall_file(output_path: Path) -> None:
    output_path.write_text(" ".join(str(i) for i in range(136)), encoding="utf-8")


if __name__ == "__main__":
    write_wall_file(Path(__file__).resolve().parent / "examples" / "wall.txt")
