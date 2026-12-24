"""cpp/tools/parity/gap_fix_fixtures.py: what gap_spurs.py, pinholes.py, corner_joins.py and fix_gaps_and_pinholes of
shape_edits.py give for the synthetic grids (parity_data/gap_fixes), checked against the committed files, under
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
from parity.gap_fix_fixtures import GAP_FIXES_FOLDER_NAME, cases, write_gap_fix_fixtures
from parity.stage_encoding import read_fixture_array, read_stage_record

OTHER_CPU_BLAS_KERNEL = "Nehalem"  # an OpenBLAS kernel every x86-64 CPU runs, whose dot products add differently
COMMITTED_GAP_FIXES = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / GAP_FIXES_FOLDER_NAME
PORTED_FUNCTIONS = {
    "image_to_bricks.colours.gap_spurs.open_gaps",
    "image_to_bricks.colours.pinholes.fill_pinholes",
    "image_to_bricks.colours.corner_joins.join_corners",
    "image_to_bricks.mesh.shape_edits.fix_gaps_and_pinholes",
}


@cache
def _fresh_folder() -> Path:
    return write_gap_fix_fixtures(Path(support.make_temp_dir("gap_fixes_fresh")))


def _changed_cells(name: str) -> int:
    """How many cells the output grid of a case changed."""
    folder = _fresh_folder()
    record: dict[str, Any] = read_stage_record(folder, name)
    before: NDArray[np.bool_] = read_fixture_array(folder, record["inputs"]["grid"]).astype(np.bool_)
    after: NDArray[np.bool_] = read_fixture_array(folder, record["output"][0]).astype(np.bool_)
    return int((before != after).sum())


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_GAP_FIXES, _fresh_folder()) == [], (
        "cpp/tests/parity_data/gap_fixes is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_another_blas_kernel_writes_the_same_bytes() -> None:
    folder = support.make_temp_dir("gap_fixes_other_kernel")
    script = (
        "import sys; from pathlib import Path; sys.path.insert(0, sys.argv[1]); "
        "from parity.gap_fix_fixtures import write_gap_fix_fixtures; write_gap_fix_fixtures(Path(sys.argv[2]))"
    )
    tools_folder = os.path.join(support.PROJECT_DIR, "cpp", "tools")
    environment = {**os.environ, "OPENBLAS_CORETYPE": OTHER_CPU_BLAS_KERNEL}
    subprocess.run(
        [sys.executable, "-c", script, tools_folder, folder], cwd=support.PROJECT_DIR, env=environment, check=True
    )
    assert describe_stale_fixtures(_fresh_folder(), Path(folder) / GAP_FIXES_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    assert {case.function for case in cases().values()} == PORTED_FUNCTIONS


def test_spurs_with_a_cell_above_or_below_and_tips_stay() -> None:
    assert _changed_cells("open_gaps_spur_in_the_only_layer") == 1
    for name in ("spur_with_a_cell_above", "spur_with_a_cell_below", "tip_links_nothing"):
        assert _changed_cells(f"open_gaps_{name}") == 0


def test_holes_up_to_the_limit_are_closed_and_an_untouched_line_stays_open() -> None:
    assert _changed_cells("fill_pinholes_hole_of_the_limit") == 3
    assert _changed_cells("fill_pinholes_hole_over_the_limit") == 0
    assert _changed_cells("fill_pinholes_middle_of_a_square_hole_touches_nothing") == 8


def test_corners_are_joined_only_within_the_slab_and_the_part_limit() -> None:
    assert _changed_cells("join_corners_body_at_the_slab_edge") == 1
    assert _changed_cells("join_corners_body_one_layer_too_far") == 0
    assert _changed_cells("join_corners_part_of_the_limit") == 1
    assert _changed_cells("join_corners_part_over_the_limit") == 0


if __name__ == "__main__":
    support.run_tests(globals())
