# Architecture

## Purpose

`maj` provides a Japanese Mahjong reinforcement learning stack:

- C++ core engine in `src/`
- Python package and training logic in `mahjong/`
- Python tests in `tests/`

## Boundaries

- C++ implements performance-critical Mahjong logic.
- Python orchestrates environments, agents, and training workflows.
- pybind11/scikit-build-core expose C++ functionality to Python.

## Build and Runtime

- Dependencies managed with `uv`.
- Primary test command: `uv run pytest tests/ -q`.
