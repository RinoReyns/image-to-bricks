"""Compare two folder trees of parity fixtures (--check of make_stage_fixtures.py). A pack (fixture_pack.py: cases.json
and the arrays.<n>.bin next to it) is compared case by case and array by array: the same cases, the same records, the
same arrays byte for byte, except the float64 arrays listed in FLOAT64_TOLERANCE_BY_NAME_PREFIX and the float32 ones
in FLOAT32_RELATIVE_TOLERANCE_BY_NAME_PREFIX. Every other file (the
GLB files, the model files, option_defaults.json) is compared byte for byte."""

from pathlib import Path

import numpy as np
from parity.fixture_pack import PACK_FILE_NAME, FixturePack, parse_pack_text

FIXTURE_SUFFIXES = (".bin", ".json", ".glb")
FLOAT64_DTYPE = "<f8"  # stage_encoding writes arrays little-endian
# Fixture arrays compared value by value within a tolerance instead of byte for byte: their values come from numpy's
# exp, whose last bit differs between platforms (docs/cpp_port/DEVIATIONS.md D1; the user's decision 2026-12-08), or
# from its sine and cosine, which differ the same way (D2; mesh_edit_fixtures.py: `trig_` cases, `rotation_matrices`).
# Prefix of the array name (the names are those of the arrays in cases.json) -> largest accepted absolute difference of
# one float64 value.
FLOAT64_TOLERANCE_BY_NAME_PREFIX = {"gaussian_filter.output.": 1e-12, "trig_": 1e-9, "rotation_matrices.": 1e-9}
FLOAT32_DTYPE = "<f4"
# Float32 arrays compared within a relative tolerance: the CIEDE2000 distances of palette_fixtures.py come from numpy's
# float32 sin, cos, exp, arctan2 and power, whose SIMD / SVML loops give other last bits on other CPUs and OSes
# (DEVIATIONS.md D4, the user's decision 2026-12-24).
# Prefix -> largest accepted |committed - fresh| / max(1, |committed|).
FLOAT32_RELATIVE_TOLERANCE_BY_NAME_PREFIX = {"ciede2000_": 1e-5}


def list_fixture_files(root: Path) -> set[str]:
    """Relative paths ("case/cases.json") of the fixture files under root (empty if root does not exist)."""
    return {path.relative_to(root).as_posix() for path in root.rglob("*") if path.suffix in FIXTURE_SUFFIXES}


def _is_blob_of_pack(name: str, files: set[str]) -> bool:
    """A blob file (arrays.<n>.bin) of a folder that has a cases.json: its content is compared through the pack."""
    folder = Path(name).parent
    return name.endswith(".bin") and (folder / PACK_FILE_NAME).as_posix() in files


def _float64_tolerance(array_name: str) -> float | None:
    """The tolerance of a float64 array, None for an array compared byte for byte."""
    for prefix, tolerance in FLOAT64_TOLERANCE_BY_NAME_PREFIX.items():
        if array_name.startswith(prefix):
            return tolerance
    return None


def _float32_relative_tolerance(array_name: str) -> float | None:
    """The relative tolerance of a float32 array, None for an array compared otherwise."""
    for prefix, tolerance in FLOAT32_RELATIVE_TOLERANCE_BY_NAME_PREFIX.items():
        if array_name.startswith(prefix):
            return tolerance
    return None


def _is_close_float32(committed: bytes, fresh: bytes, tolerance: float) -> bool:
    """Two float32 arrays of the same length whose values differ by at most tolerance * max(1, |committed|)."""
    if len(committed) != len(fresh):
        return False
    expected = np.frombuffer(committed, FLOAT32_DTYPE).astype(np.float64)
    actual = np.frombuffer(fresh, FLOAT32_DTYPE).astype(np.float64)
    return bool(np.all(np.abs(actual - expected) <= tolerance * np.maximum(1.0, np.abs(expected))))


def _is_same_array(committed: bytes, fresh: bytes, array_name: str) -> bool:
    """Same bytes, or two float64 arrays of the same length within the tolerance of the name, or two float32 arrays
    within the relative tolerance of the name."""
    if committed == fresh:
        return True
    relative_tolerance = _float32_relative_tolerance(array_name)
    if relative_tolerance is not None:
        return _is_close_float32(committed, fresh, relative_tolerance)
    tolerance = _float64_tolerance(array_name)
    if tolerance is None or len(committed) != len(fresh):
        return False
    differences = np.abs(np.frombuffer(committed, FLOAT64_DTYPE) - np.frombuffer(fresh, FLOAT64_DTYPE))
    return bool(np.all(differences <= tolerance))


def _array_bytes(pack: FixturePack, array_name: str) -> bytes:
    place = pack.location_by_array[array_name]
    with (pack.folder / place.file).open("rb") as stream:
        stream.seek(place.offset)
        return stream.read(place.size)


def _mentions(value: object, array_name: str) -> bool:
    """Whether an array entry that names array_name is anywhere in value (a part of a record)."""
    if isinstance(value, dict):
        return value.get("array") == array_name or any(_mentions(item, array_name) for item in value.values())
    if isinstance(value, list):
        return any(_mentions(item, array_name) for item in value)
    return False


def _case_of_array(pack: FixturePack, array_name: str) -> str:
    """The first case (by name) whose record names the array; "?" for an array no case names."""
    return next((case for case in pack.case_names if _mentions(pack.record_by_case[case], array_name)), "?")


def _describe_pack_differences(name: str, committed: FixturePack, fresh: FixturePack) -> list[str]:
    """One line per difference between two packs; name is the path of their cases.json. Every line names the case."""
    problems = [
        f"missing (not committed): {name}: case {case}"
        for case in sorted(set(fresh.case_names) - set(committed.case_names))
    ]
    problems += [
        f"stale (no longer recorded): {name}: case {case}"
        for case in sorted(set(committed.case_names) - set(fresh.case_names))
    ]
    problems += [
        f"differs: {name}: case {case}"
        for case in sorted(set(committed.case_names) & set(fresh.case_names))
        if committed.record_by_case[case] != fresh.record_by_case[case]
    ]
    problems += [
        f"missing (not committed): {name}: case {_case_of_array(fresh, array)}: array {array}"
        for array in sorted(set(fresh.location_by_array) - set(committed.location_by_array))
    ]
    problems += [
        f"stale (no longer recorded): {name}: case {_case_of_array(committed, array)}: array {array}"
        for array in sorted(set(committed.location_by_array) - set(fresh.location_by_array))
    ]
    problems += [
        f"differs: {name}: case {_case_of_array(fresh, array)}: array {array}"
        for array in sorted(set(committed.location_by_array) & set(fresh.location_by_array))
        if not _is_same_array(_array_bytes(committed, array), _array_bytes(fresh, array), array)
    ]
    return problems


def _read_pack_file(root: Path, name: str) -> FixturePack:
    path = root / name
    return parse_pack_text(path.parent, path.read_bytes())


FIRST_DIFFERING_LINES_SHOWN = 3  # how many differing lines of a plain file the report quotes


def _first_differing_lines(committed: bytes, fresh: bytes) -> list[str]:
    """The first lines (as repr, so line ends show) where two plain files differ."""
    committed_lines = committed.decode("utf-8", errors="replace").splitlines(keepends=True)
    fresh_lines = fresh.decode("utf-8", errors="replace").splitlines(keepends=True)
    lines = [f"    {len(committed_lines)} committed lines, {len(fresh_lines)} fresh lines"]
    shown = 0
    for number, (old_line, new_line) in enumerate(zip(committed_lines, fresh_lines, strict=False), start=1):
        if old_line != new_line and shown < FIRST_DIFFERING_LINES_SHOWN:
            lines += [f"    line {number} committed: {old_line!r}", f"    line {number} fresh:     {new_line!r}"]
            shown += 1
    return lines


def describe_stale_fixtures(committed_root: Path, fresh_root: Path) -> list[str]:
    """One line per difference between the committed fixtures and freshly recorded ones ([] = up to date)."""
    committed = list_fixture_files(committed_root)
    fresh = list_fixture_files(fresh_root)
    problems = [f"missing (not committed): {name}" for name in sorted(fresh - committed)]
    problems += [f"stale (no longer recorded): {name}" for name in sorted(committed - fresh)]
    for name in sorted(committed & fresh):
        if _is_blob_of_pack(name, committed & fresh):
            continue
        if Path(name).name == PACK_FILE_NAME:
            problems += _describe_pack_differences(
                name, _read_pack_file(committed_root, name), _read_pack_file(fresh_root, name)
            )
        elif (committed_root / name).read_bytes() != (fresh_root / name).read_bytes():
            details = _first_differing_lines((committed_root / name).read_bytes(), (fresh_root / name).read_bytes())
            problems.append("\n".join([f"differs: {name}", *details]))
    return problems
