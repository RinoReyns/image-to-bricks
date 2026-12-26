"""cpp/tools/parity/anchor_merge_fixtures.py: what placement._anchor_floating and then _merge_plates make of the pieces
after the tie_repair pack's repairs and of seeded block scenes, and the order of the sizes the anchoring tries
(parity_data/anchor_merge), checked against the committed files and against what the cases are meant to show. The
golden cells come from the committed golden packs, the repaired pieces from the committed tie_repair pack. Needs
trimesh."""

import os
import sys
from functools import cache
from pathlib import Path
from typing import Any

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.anchor_merge_fixtures import (
    ANCHOR_MERGE_FOLDER_NAME,
    PASSES_FUNCTION,
    SCENES,
    SIZES_FUNCTION,
    cases,
)
from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.placement_fixtures import write_records
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.packing.anchor_floating import ANCHOR_EXTRA_SIZES
from image_to_bricks.packing.assembly import SIZES
from image_to_bricks.stock import Stock

PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
COMMITTED_ANCHOR_MERGE = PARITY_DATA_DIR / ANCHOR_MERGE_FOLDER_NAME
FLOATING_BEFORE, FLOATING_AFTER, RETILINGS = range(3)  # places in a case's anchor counts
MERGES = 2  # place in a case's merge counts (pieces before, pieces after, merges)


@cache
def _public_stock() -> Stock:
    with support.quiet_stdout():
        return Stock.from_csv(os.path.join(support.PUBLIC_FIXTURES_DIR, "stock.csv"))


@cache
def _cases() -> dict[str, Any]:
    return dict(cases(PARITY_DATA_DIR, _public_stock()))


@cache
def _fresh_folder() -> Path:
    destination = Path(support.make_temp_dir("anchor_merge_fresh"))
    return write_records(destination / ANCHOR_MERGE_FOLDER_NAME, _cases())


def _record(name: str) -> dict[str, Any]:
    record: dict[str, Any] = read_stage_record(_fresh_folder(), name)
    return record


def _array(entry: dict[str, Any]) -> NDArray[Any]:
    array: NDArray[Any] = read_fixture_array(_fresh_folder(), entry)
    return array


def _passes_names() -> list[str]:
    return [name for name, case in _cases().items() if case.function == PASSES_FUNCTION]


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_ANCHOR_MERGE, _fresh_folder()) == [], (
        "cpp/tests/parity_data/anchor_merge is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limits() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(_cases())
    text = (folder / PACK_FILE_NAME).read_bytes()
    assert b"\r" not in text
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_the_cases_are_passes_and_size_orders() -> None:
    assert {case.function for case in _cases().values()} == {PASSES_FUNCTION, SIZES_FUNCTION}


def test_a_golden_case_names_its_repair_case_and_a_scene_stores_its_grid_and_pieces() -> None:
    assert _record("robot_own")["inputs"] == {"repair_case": "robot_own"}
    assert _record("robot_plates_only")["inputs"] == {"repair_case": "robot_own", "anchor_floating": 1}
    for name in SCENES:
        assert {"grid", "pieces", "tie_min_hanging_pieces"} <= set(_record(name)["inputs"]), name


def test_anchoring_and_merging_both_happen_and_each_scene_changes_its_pieces() -> None:
    outputs = [_cases()[name].output for name in _passes_names()]
    assert any(output.anchor_counts[RETILINGS] > 0 for output in outputs)
    assert any(output.anchor_counts[FLOATING_AFTER] < output.anchor_counts[FLOATING_BEFORE] for output in outputs)
    assert any(output.merge_counts[MERGES] > 0 for output in outputs)
    for name in SCENES:
        pieces = _array(_record(name)["inputs"]["pieces"]).astype(np.int32)
        assert not np.array_equal(pieces, _cases()[name].output.merged), name


def test_the_plates_only_mode_changes_some_golden_result() -> None:
    assert any(
        not np.array_equal(_cases()[f"{model}_own"].output.anchored, _cases()[f"{model}_plates_only"].output.anchored)
        for model in ("robot", "frog", "bear")
    )


def test_the_tried_sizes_hold_the_extra_sizes_largest_first() -> None:
    for name in ("anchor_sizes_standard", "anchor_sizes_stock"):
        rows = [tuple(row) for row in _cases()[name].output.tolist()]
        assert set(ANCHOR_EXTRA_SIZES) | set(SIZES) <= set(rows), name
        areas = [width * depth for width, depth in rows]
        assert areas == sorted(areas, reverse=True), name
        assert len(set(rows)) == len(rows), name


if __name__ == "__main__":
    support.run_tests(globals())
