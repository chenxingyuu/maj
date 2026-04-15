# Quality Gates

## Required Before Completion

1. Harness surface check:
   - `bash scripts/validate-repo.sh`
2. Project test check:
   - `uv run pytest tests/ -q`

## CI Enforcement

These gates are also enforced in CI via:

- `.github/workflows/harness-quality-gates.yml`

## Completion Evidence

A completed task must include:

- What changed (files and scope)
- What was validated (commands and outcomes)
- Known risks or unverified areas
- Next smallest high-value follow-up

## Failure Classification

When a run fails, classify one primary cause:

- Context
- Tooling
- Constraint
- Test
