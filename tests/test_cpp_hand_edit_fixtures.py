"""cpp/tools/parity/hand_edit_fixtures.py: what fur_ovals.py, hand_edits.py, cape_carve.py and `_finish_colours` of
colour_sampling.py give for the synthetic figures (parity_data/hand_edits), checked against the committed files, under
another OpenBLAS kernel, and against what the cases are meant to show. Needs trimesh."""

import os
import subprocess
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
from parity.hand_edit_fixtures import BAND_TABLE_COUNTS, HAND_EDITS_FOLDER_NAME, cases, write_hand_edit_fixtures
from parity.stage_encoding import read_fixture_array, read_stage_record

OTHER_CPU_BLAS_KERNEL = "Nehalem"  # an OpenBLAS kernel every x86-64 CPU runs, whose dot products add differently
COMMITTED_HAND_EDITS = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / HAND_EDITS_FOLDER_NAME
PORTED_FUNCTIONS = {
    "image_to_bricks.colours.fur_ovals.band_index",
    "image_to_bricks.colours.fur_ovals.apply_front_ovals",
    "image_to_bricks.colours.hand_edits.paint_front_ovals",
    "image_to_bricks.colours.hand_edits.apply_paints",
    "image_to_bricks.colours.cape_carve._back_direction",
    "image_to_bricks.colours.cape_carve.carve_cape_gap",
    "image_to_bricks.colours.colour_sampling._finish_colours",
}
CAPE_SIDES = ("y-", "y+", "x-", "x+")
CAPED_CELLS = 4 * 10  # the cape covers 4 lines in each of the 10 layers: one gap cell each
IRREGULAR_CELLS = 2 * 4  # lines 3 (hole behind the gap) and 4 (White cape cell) in layers 3..6 are not carved


@cache
def _fresh_folder() -> Path:
    return write_hand_edit_fixtures(Path(support.make_temp_dir("hand_edits_fresh")))


@cache
def _case_functions() -> dict[str, str]:
    """The recorded function of every case by name (the hand edits print a line each, silenced here)."""
    with support.quiet_stdout():
        return {name: case.function for name, case in cases().items()}


def _record(name: str) -> dict[str, Any]:
    record: dict[str, Any] = read_stage_record(_fresh_folder(), name)
    return record


def _array(entry: dict[str, Any]) -> NDArray[Any]:
    array: NDArray[Any] = read_fixture_array(_fresh_folder(), entry)
    return array


def _removed_cells(name: str) -> int:
    """How many cells the carve of a case removed."""
    record = _record(name)
    before = _array(record["inputs"]["grid"]).astype(np.bool_)
    after = _array(record["output"][0]).astype(np.bool_)
    return int((before & ~after).sum())


def _changed_colours(name: str) -> int:
    """How many cells the paints of a case recoloured."""
    record = _record(name)
    return int((_array(record["inputs"]["lego"]) != _array(record["output"])).sum())


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_HAND_EDITS, _fresh_folder()) == [], (
        "cpp/tests/parity_data/hand_edits is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_another_blas_kernel_writes_the_same_bytes() -> None:
    folder = support.make_temp_dir("hand_edits_other_kernel")
    script = (
        "import sys; from pathlib import Path; sys.path.insert(0, sys.argv[1]); "
        "from parity.hand_edit_fixtures import write_hand_edit_fixtures; write_hand_edit_fixtures(Path(sys.argv[2]))"
    )
    tools_folder = os.path.join(support.PROJECT_DIR, "cpp", "tools")
    environment = {**os.environ, "OPENBLAS_CORETYPE": OTHER_CPU_BLAS_KERNEL}
    subprocess.run(
        [sys.executable, "-c", script, tools_folder, folder], cwd=support.PROJECT_DIR, env=environment, check=True
    )
    assert describe_stale_fixtures(_fresh_folder(), Path(folder) / HAND_EDITS_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(_case_functions())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    assert set(_case_functions().values()) == PORTED_FUNCTIONS


def test_band_table_has_every_band_and_cells_outside() -> None:
    bands = _array(_record("band_index_table")["output"])
    assert set(np.unique(bands).tolist()) == set(range(max(BAND_TABLE_COUNTS) + 1))  # 0 = outside, band + 1 inside


def test_capes_are_carved_on_every_side_except_the_irregular_lines() -> None:
    for side in CAPE_SIDES:
        assert _removed_cells(f"carve_cape_{side}_whole") == CAPED_CELLS - IRREGULAR_CELLS
        back_side = [1 if side[0] == "y" else 2, -1 if side[1] == "-" else 1]
        assert _record(f"carve_back_direction_cape_{side}")["output"][0] == back_side


def test_a_tie_between_sides_takes_the_first_and_odd_boxes_paint_as_python_slices() -> None:
    assert _record("carve_back_direction_tie_takes_the_first_side")["output"] == [[1, -1], 1.0]
    assert _changed_colours("paints_seed_0_negative_bounds") > 0
    assert _changed_colours("paints_seed_0_reversed_box") == 0


if __name__ == "__main__":
    support.run_tests(globals())
