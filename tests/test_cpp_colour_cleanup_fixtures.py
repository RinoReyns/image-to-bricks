"""cpp/tools/parity/colour_cleanup_fixtures.py: what color_cleanup.py, trim_snap.py and surface_cleanup.py give for the
synthetic grids (parity_data/colour_cleanup), checked against the committed files, under another OpenBLAS kernel, and
against what the cases are meant to show. Needs trimesh."""

import os
import subprocess
import sys
from collections.abc import Mapping
from functools import cache
from pathlib import Path
from typing import Any

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.colour_cleanup_fixtures import COLOUR_CLEANUP_FOLDER_NAME, cases, write_colour_cleanup_fixtures
from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.stage_encoding import read_fixture_array, read_stage_record

OTHER_CPU_BLAS_KERNEL = "Nehalem"  # an OpenBLAS kernel every x86-64 CPU runs, whose dot products add differently
COMMITTED_COLOUR_CLEANUP = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / COLOUR_CLEANUP_FOLDER_NAME
PORTED_FUNCTIONS = {
    "image_to_bricks.colours.color_cleanup.despeckle",
    "image_to_bricks.colours.color_cleanup.neutral_enclaves",
    "image_to_bricks.colours.color_cleanup.dark_enclaves",
    "image_to_bricks.colours.trim_snap.snap_all",
    "image_to_bricks.colours.trim_snap.clear_strays",
    "image_to_bricks.colours.surface_cleanup.smooth_lego_colors",
    "image_to_bricks.colours.surface_cleanup.absorb_small_color_regions_3d",
    "image_to_bricks.colours.surface_cleanup.recolour_from_neighbours",
    "image_to_bricks.colours.surface_cleanup.apply_color_overrides",
    "image_to_bricks.colours.surface_cleanup.trim_ring_mask",
    "image_to_bricks.colours.surface_cleanup.apply_automatic_colour_cleanup",
    "image_to_bricks.colours.surface_cleanup.snap_trim_to_rings",
}
RIGHT_BOOT = (slice(None), slice(5, 8))  # [y, x] of the right boot in the snap scenes


@cache
def _fresh_folder() -> Path:
    return write_colour_cleanup_fixtures(Path(support.make_temp_dir("colour_cleanup_fresh")))


def _array(entry: Mapping[str, Any]) -> NDArray[Any]:
    return read_fixture_array(_fresh_folder(), entry)


def _record(name: str) -> dict[str, Any]:
    record: dict[str, Any] = read_stage_record(_fresh_folder(), name)
    return record


def _recoloured_cells(name: str) -> int:
    """How many cells the output colours of a case changed (the colours alone or the first of a tuple)."""
    record = _record(name)
    output = record["output"][0] if isinstance(record["output"], list) else record["output"]
    before = _array(record["inputs"]["lego"])
    return int((before != _array(output)).sum())


def _ring_cells(name: str) -> NDArray[np.bool_]:
    """The rings of the first trim colour that a trim_ring_mask or snap_all case gives."""
    record = _record(name)
    trim = record["output"]["pairs"] if "pairs" in record["output"] else record["output"][0]["pairs"]
    return _array(trim[0][1][0]).astype(np.bool_)


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_COLOUR_CLEANUP, _fresh_folder()) == [], (
        "cpp/tests/parity_data/colour_cleanup is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_another_blas_kernel_writes_the_same_bytes() -> None:
    folder = support.make_temp_dir("colour_cleanup_other_kernel")
    script = (
        "import sys; from pathlib import Path; sys.path.insert(0, sys.argv[1]); "
        "from parity.colour_cleanup_fixtures import write_colour_cleanup_fixtures; "
        "write_colour_cleanup_fixtures(Path(sys.argv[2]))"
    )
    tools_folder = os.path.join(support.PROJECT_DIR, "cpp", "tools")
    environment = {**os.environ, "OPENBLAS_CORETYPE": OTHER_CPU_BLAS_KERNEL}
    subprocess.run(
        [sys.executable, "-c", script, tools_folder, folder], cwd=support.PROJECT_DIR, env=environment, check=True
    )
    assert describe_stale_fixtures(_fresh_folder(), Path(folder) / COLOUR_CLEANUP_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    assert {case.function for case in cases().values()} == PORTED_FUNCTIONS


def test_limits_are_met_exactly_and_missed_by_one_cell() -> None:
    expected = {
        "smooth_lego_colors_majority_reached": 1,
        "smooth_lego_colors_majority_one_short": 0,
        "absorb_small_color_regions_3d_region_of_the_limit_stays": 0,
        "absorb_small_color_regions_3d_region_one_under_the_limit": 2,
        "despeckle_pair_of_the_limit": 2,
        "despeckle_pair_over_the_limit": 0,
        "neutral_enclaves_border_share_exactly_the_limit": 2,
        "neutral_enclaves_border_share_under_the_limit": 0,
        "dark_enclaves_border_share_exactly_the_limit": 4,
        "dark_enclaves_border_share_under_the_limit": 0,
        "dark_enclaves_region_over_the_size_limit": 0,
    }
    assert {name: _recoloured_cells(name) for name in expected} == expected


def test_trim_rings_need_the_fraction_and_take_the_next_layer() -> None:
    assert _ring_cells("trim_ring_mask_coverage_exactly_the_fraction").sum() == 12
    assert _ring_cells("trim_ring_mask_coverage_one_cell_short").sum() == 0
    brim = _ring_cells("trim_ring_mask_busiest_layer_fails_the_next_passes")
    assert brim[1].sum() == 12 and brim[0].sum() == 0


def test_snapping_reaches_exactly_the_limit_and_the_lower_ring() -> None:
    assert _ring_cells("snap_all_gap_of_the_limit")[2][RIGHT_BOOT].sum() == 8
    assert _ring_cells("snap_all_gap_over_the_limit")[2][RIGHT_BOOT].sum() == 0
    equal_gaps = _ring_cells("snap_all_equal_gaps_take_the_lower_ring")
    assert equal_gaps[2][RIGHT_BOOT].sum() == 8 and equal_gaps[10][RIGHT_BOOT].sum() == 0
    assert _ring_cells("snap_all_area_ratio_exactly_the_limit")[2][RIGHT_BOOT].sum() > 0
    assert _ring_cells("snap_all_area_ratio_under_the_limit")[2][RIGHT_BOOT].sum() == 0
    assert _ring_cells("snap_all_trim_apart_from_the_body")[2][RIGHT_BOOT].sum() == 0


if __name__ == "__main__":
    support.run_tests(globals())
