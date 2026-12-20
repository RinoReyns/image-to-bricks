"""Compare two folder trees of parity fixtures (--check of make_stage_fixtures.py): byte for byte, except the float64
arrays listed in FLOAT64_TOLERANCE_BY_NAME_PREFIX."""

from pathlib import Path

import numpy as np

FIXTURE_SUFFIXES = (".bin", ".json", ".glb")
FLOAT64_DTYPE = "<f8"  # stage_encoding writes arrays little-endian
# Fixture arrays compared value by value within a tolerance instead of byte for byte: their values come from numpy's
# exp, whose last bit differs between platforms (docs/cpp_port/DEVIATIONS.md D1; the user's decision 2026-12-08), or
# from its sine and cosine, which differ the same way (D2; mesh_edit_fixtures.py: `trig_` cases, `rotation_matrices`).
# Prefix of the file name (without its folder: the trees compared may be parity_data or parity_data/numeric) -> largest
# accepted absolute difference of one float64 value.
FLOAT64_TOLERANCE_BY_NAME_PREFIX = {"gaussian_filter.output.": 1e-12, "trig_": 1e-9, "rotation_matrices.": 1e-9}


def list_fixture_files(root: Path) -> set[str]:
    """Relative paths ("case/stage.json") of the fixture files under root (empty if root does not exist)."""
    return {path.relative_to(root).as_posix() for path in root.rglob("*") if path.suffix in FIXTURE_SUFFIXES}


def _float64_tolerance(name: str) -> float | None:
    """The tolerance of a float64 array file, None for a file compared byte for byte."""
    file_name = Path(name).name
    for prefix, tolerance in FLOAT64_TOLERANCE_BY_NAME_PREFIX.items():
        if file_name.startswith(prefix) and file_name.endswith(".bin"):
            return tolerance
    return None


def _is_same_fixture(committed: bytes, fresh: bytes, name: str) -> bool:
    """Same bytes, or two float64 arrays of the same length within the file's tolerance."""
    if committed == fresh:
        return True
    tolerance = _float64_tolerance(name)
    if tolerance is None or len(committed) != len(fresh):
        return False
    differences = np.abs(np.frombuffer(committed, FLOAT64_DTYPE) - np.frombuffer(fresh, FLOAT64_DTYPE))
    return bool(np.all(differences <= tolerance))


def describe_stale_fixtures(committed_root: Path, fresh_root: Path) -> list[str]:
    """One line per difference between the committed fixtures and freshly recorded ones ([] = up to date)."""
    committed = list_fixture_files(committed_root)
    fresh = list_fixture_files(fresh_root)
    problems = [f"missing (not committed): {name}" for name in sorted(fresh - committed)]
    problems += [f"stale (no longer recorded): {name}" for name in sorted(committed - fresh)]
    problems += [
        f"differs: {name}"
        for name in sorted(committed & fresh)
        if not _is_same_fixture((committed_root / name).read_bytes(), (fresh_root / name).read_bytes(), name)
    ]
    return problems
