"""cpp/tools/parity/voxel_grid_fixtures.py: what image_to_bricks/mesh/voxelize.py gives for the synthetic grids and
meshes (parity_data/voxel_grids), checked against the committed files and against what the cases are meant to show.
Needs trimesh."""

import os
import sys
from functools import cache
from pathlib import Path

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.stage_encoding import read_fixture_array, read_stage_record
from parity.voxel_grid_fixtures import VOXEL_GRIDS_FOLDER_NAME, cases, write_voxel_grid_fixtures

COMMITTED_VOXEL_GRIDS = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / VOXEL_GRIDS_FOLDER_NAME
PORTED_FUNCTIONS = {
    "image_to_bricks.mesh.voxelize._reconnect",
    "image_to_bricks.mesh.voxelize.downsample_voxels",
    "image_to_bricks.mesh.voxelize.voxelize_mesh",
    "image_to_bricks.mesh.voxelize.voxels_to_lego_units",
    "image_to_bricks.mesh.voxelize.surface_mask",
}
BOX_CASES_THAT_SELECT_CELLS = ("inside", "negative_bounds", "past_the_end", "asymmetric")
VOXELIZE_CASES = (
    "voxelize_without_supersampling",
    "voxelize_supersample_3",
    "voxelize_supersample_3_no_thin_cells",
    "voxelize_supersample_3_with_box",
)


@cache
def _fresh_folder() -> Path:
    return write_voxel_grid_fixtures(Path(support.make_temp_dir("voxel_grids_fresh")))


def _output_grid(name: str) -> NDArray[np.bool_]:
    """The first array of the case's output: the grid (or matrix) it returns."""
    folder = _fresh_folder()
    output = read_stage_record(folder, name)["output"]
    entry = output[0] if isinstance(output, list) else output
    grid: NDArray[np.bool_] = read_fixture_array(folder, entry).astype(np.bool_)
    return grid


def _input_grid(name: str, input_name: str) -> NDArray[np.bool_]:
    folder = _fresh_folder()
    grid: NDArray[np.bool_] = read_fixture_array(folder, read_stage_record(folder, name)["inputs"][input_name])
    return grid.astype(np.bool_)


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_VOXEL_GRIDS, _fresh_folder()) == [], (
        "cpp/tests/parity_data/voxel_grids is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = write_voxel_grid_fixtures(Path(support.make_temp_dir("voxel_grids_second")))
    assert describe_stale_fixtures(_fresh_folder(), second) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    assert {case.function for case in cases().values()} == PORTED_FUNCTIONS


def test_every_reconnect_case_joins_pieces() -> None:
    for name in cases():
        if name.startswith("reconnect_"):
            assert _output_grid(name).sum() > _input_grid(name, "final").sum(), name


def test_the_boxes_that_select_cells_keep_more_and_the_empty_box_keeps_nothing_more() -> None:
    without_box = _output_grid("downsample_on_the_limits")
    for box_name in BOX_CASES_THAT_SELECT_CELLS:
        assert _output_grid(f"downsample_box_{box_name}").sum() > without_box.sum(), box_name
    assert np.array_equal(_output_grid("downsample_box_start_after_stop"), without_box)


def test_a_box_threshold_above_the_thin_one_changes_nothing() -> None:
    assert np.array_equal(_output_grid("downsample_box_threshold_above_thin"), _output_grid("downsample_on_the_limits"))


def test_a_count_exactly_on_the_threshold_is_kept() -> None:
    assert _output_grid("downsample_one_third_of_27").sum() == 1


def test_the_voxelize_cases_give_different_grids() -> None:
    grids = [_output_grid(name).tobytes() for name in VOXELIZE_CASES]
    assert len(set(grids)) == len(VOXELIZE_CASES)


if __name__ == "__main__":
    support.run_tests(globals())
