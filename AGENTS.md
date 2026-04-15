# AGENTS.md

## Start Here

Use this file as the repo navigation entrypoint for agent work.

1. Read `docs/INDEX.md` for the map.
2. Read `docs/QUALITY-GATES.md` for required checks.
3. Run `scripts/validate-repo.sh` before marking work complete.

## Execution Contract

- Keep durable requirements in versioned files, not chat memory.
- Prefer small, verified changes over large unverified batches.
- Treat failed checks as blockers unless explicitly waived.

## Quick Commands

- Validate harness surface: `bash scripts/validate-repo.sh`
- Run tests: `uv run pytest tests/ -q`
