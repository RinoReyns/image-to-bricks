"""cpp/tools/parity/shape_edit_fixtures.py: what shape_edits.py, drop_cells.py and ground_overhangs.py give for the
synthetic grids (parity_data/shape_edits), checked against the committed files and against what the cases are meant to
show. Needs trimesh."""

import os
import sys
from functools import cache
from pathlib import Path
from typing import Any

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.shape_edit_fixtures import SHAPE_EDITS_FOLDER_NAME, cases, write_shape_edit_fixtures
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.mesh import shape_edits

COMMITTED_SHAPE_EDITS = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / SHAPE_EDITS_FOLDER_NAME
PORTED_FUNCTIONS = {
    "image_to_bricks.mesh.shape_edits.thicken_thin",
    "image_to_bricks.mesh.shape_edits.widen_joints",
    "image_to_bricks.mesh.shape_edits.thicken_sheets",
    "image_to_bricks.mesh.shape_edits.add_prop",
    "image_to_bricks.mesh.drop_cells.drop_cells_in_boxes",
    "image_to_bricks.mesh.ground_overhangs.ground_overhangs",
}


@cache
def _fresh_folder() -> Path:
    return write_shape_edit_fixtures(Path(support.make_temp_dir("shape_edits_fresh")))


def _added_cells(name: str) -> int:
    """How many more cells the output grid of a case has than its input grid."""
    folder = _fresh_folder()
    record: dict[str, Any] = read_stage_record(folder, name)
    before: NDArray[np.bool_] = read_fixture_array(folder, record["inputs"]["grid"]).astype(np.bool_)
    after: NDArray[np.bool_] = read_fixture_array(folder, record["output"][0]).astype(np.bool_)
    return int(after.sum()) - int(before.sum())


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_SHAPE_EDITS, _fresh_folder()) == [], (
        "cpp/tests/parity_data/shape_edits is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = write_shape_edit_fixtures(Path(support.make_temp_dir("shape_edits_second")))
    assert describe_stale_fixtures(_fresh_folder(), second) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    assert {case.function for case in cases().values()} == PORTED_FUNCTIONS


def test_negative_layers_are_plain_numbers_when_thickening_and_slices_for_sheets() -> None:
    assert _added_cells("thicken_thin_box_negative_last_layer") == 0
    assert _added_cells("widen_joints_box_negative_last_layer") == 0
    assert _added_cells("thicken_sheets_up_negative_last_layer") > 0


def test_only_a_part_up_to_the_largest_size_gets_a_wider_joint() -> None:
    for place in ("above", "below"):
        assert _added_cells(f"widen_joints_part_of_24_{place}") == 1
        assert _added_cells(f"widen_joints_part_of_25_{place}") == 0


def test_gaps_and_columns_exactly_on_their_limits_are_filled() -> None:
    assert _added_cells("ground_overhangs_columns_gap_0_column_3") == 0
    # Gaps of 1 and 2 under columns of 3, 4 and 5 plates, and the two gaps (1 and 2) of the 5 columns in the last row.
    assert _added_cells("ground_overhangs_columns_gap_2_column_3") == 3 * (1 + 2) + 5 * (1 + 2)


def test_a_post_more_than_twice_as_wide_as_the_grid_fails_in_python() -> None:
    """The C++ add_prop refuses it with an itb::Error; there is no result to record."""
    hanging = np.zeros((2, 2, 9), np.bool_)
    hanging[1, 0, 0] = True
    whole = (slice(0, 2), slice(0, 2), slice(0, 9))
    assert shape_edits.add_prop(hanging, whole, 4)[1].any()
    try:
        shape_edits.add_prop(hanging, whole, 5)
    except IndexError:
        return
    raise AssertionError("add_prop accepted a post of 5 studs on a grid of 2 rows")


if __name__ == "__main__":
    support.run_tests(globals())
