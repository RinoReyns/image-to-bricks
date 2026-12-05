"""Compare two folder trees of parity fixtures byte for byte (--check of make_stage_fixtures.py)."""

from pathlib import Path

FIXTURE_SUFFIXES = (".bin", ".json")


def list_fixture_files(root: Path) -> set[str]:
    """Relative paths ("case/stage.json") of the fixture files under root (empty if root does not exist)."""
    return {path.relative_to(root).as_posix() for path in root.rglob("*") if path.suffix in FIXTURE_SUFFIXES}


def describe_stale_fixtures(committed_root: Path, fresh_root: Path) -> list[str]:
    """One line per difference between the committed fixtures and freshly recorded ones ([] = up to date)."""
    committed = list_fixture_files(committed_root)
    fresh = list_fixture_files(fresh_root)
    problems = [f"missing (not committed): {name}" for name in sorted(fresh - committed)]
    problems += [f"stale (no longer recorded): {name}" for name in sorted(committed - fresh)]
    problems += [
        f"differs: {name}"
        for name in sorted(committed & fresh)
        if (committed_root / name).read_bytes() != (fresh_root / name).read_bytes()
    ]
    return problems
