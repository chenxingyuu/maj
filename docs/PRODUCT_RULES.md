# Product Rules

## Core Invariants

- Game logic correctness is non-negotiable over training speed.
- Python interfaces should remain type-hinted and stable where feasible.
- C++/Python boundary changes must include tests covering behavior.

## Change Expectations

- Avoid introducing undocumented behavioral changes.
- Prefer backward-compatible adjustments for public training entrypoints.
