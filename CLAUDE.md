# maj — Mahjong RL Engine

## Project Overview
Japanese Mahjong reinforcement learning engine. C++ core exposed to Python via pybind11/scikit-build-core. Python RL training layer (gymnasium, stable-baselines3).

## Build System
- **Build**: `uv run python -m pytest tests/ -q` or `uv sync && uv run pytest`
- **C++ rebuild**: `uv run python setup.py build_ext --inplace` (or CMake via `make`)
- **Python env**: managed by `uv` — always use `uv run` prefix
- **CMake args**: `-DBUILD_TESTS=OFF -DBUILD_PYTHON=ON`

## Project Layout
```
src/          C++ source (mahjong engine)
mahjong/      Python package (agents, env, models, train)
tests/        pytest tests (cpp/ jsonl/ python/)
build/        CMake build output (gitignored)
build_py313/  Python 3.13 wheel build artifacts (gitignored)
```

## Key Commands
```bash
uv sync                              # install deps
uv run pytest tests/ -q              # run all tests
uv run python -m mahjong.train       # start training
```

## Conventions
- C++ core: no exceptions crossing pybind11 boundary; return error codes
- Python: type hints required; gymnasium Env interface for environments
- Tests: pytest only; fixtures in tests/conftest.py

## Hook Profile
Set `ECC_HOOK_PROFILE=standard` (default). For heavy editing sessions use `minimal` to reduce hook overhead.
