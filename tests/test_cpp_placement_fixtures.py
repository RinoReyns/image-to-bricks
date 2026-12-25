"""cpp/tools/parity/placement_fixtures.py: what the figure packing of placement.py gives for the golden models and for
seeded grids (parity_data/placement), checked against the committed files and against what the cases are meant to
show. The golden cells come from the committed golden packs. Needs trimesh."""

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
from parity.placement_fixtures import FIGURE_FUNCTION, PLACEMENT_FOLDER_NAME, cases, write_placement_fixtures
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.stock import Stock

PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
COMMITTED_PLACEMENT = PARITY_DATA_DIR / PLACEMENT_FOLDER_NAME


@cache
def _public_stock() -> Stock:
    with support.quiet_stdout():
        return Stock.from_csv(os.path.join(support.PUBLIC_FIXTURES_DIR, "stock.csv"))


@cache
def _cases() -> dict[str, Any]:
    return dict(cases(PARITY_DATA_DIR, _public_stock()))


@cache
def _fresh_folder() -> Path:
    destination = Path(support.make_temp_dir("placement_fresh"))
    return write_placement_fixtures(destination, PARITY_DATA_DIR, _public_stock())


def _record(name: str) -> dict[str, Any]:
    record: dict[str, Any] = read_stage_record(_fresh_folder(), name)
    return record


def _pieces(name: str) -> NDArray[np.int32]:
    pieces: NDArray[np.int32] = read_fixture_array(_fresh_folder(), _record(name)["output"]["pieces"]).astype(np.int32)
    return pieces


def _covered_cells(name: str) -> int:
    pieces = _pieces(name)
    return int((pieces[:, 3] * pieces[:, 4] * pieces[:, 5]).sum())


def _figure_cells(model: str) -> int:
    """The filled cells above the base: the stand packs the base."""
    cells = read_stage_record(PARITY_DATA_DIR / model, "optimize_brick_placement")["inputs"]["cells"]
    grid = read_fixture_array(PARITY_DATA_DIR / model, cells["grid"])
    return int(grid[int(cells["base_layers"]) :].sum())


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_PLACEMENT, _fresh_folder()) == [], (
        "cpp/tests/parity_data/placement is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = Path(support.make_temp_dir("placement_second"))
    write_placement_fixtures(second, PARITY_DATA_DIR, _public_stock())
    assert describe_stale_fixtures(_fresh_folder(), second / PLACEMENT_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(_cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_case_is_the_figure_packing() -> None:
    assert {case.function for case in _cases().values()} == {FIGURE_FUNCTION}


def test_a_golden_case_names_its_inputs_and_covers_every_figure_cell_of_its_model() -> None:
    inputs = _record("robot_own")["inputs"]
    assert inputs["golden_case"] == "robot"
    assert inputs["stage"] == "optimize_brick_placement"
    assert "cells" not in inputs
    assert _covered_cells("robot_own") == _figure_cells("robot")


def test_each_switched_setting_changes_the_pieces_the_counts_or_the_lines() -> None:
    for model in ("robot", "frog", "bear"):
        own = _record(f"{model}_own")["output"]
        for switch in ("prefer_bricks", "harmonize_bricks", "hidden_any_colour"):
            other = _record(f"{model}_{switch}")["output"]
            changed = (
                other["counts"] != own["counts"]
                or other["lines"] != own["lines"]
                or not np.array_equal(_pieces(f"{model}_own"), _pieces(f"{model}_{switch}"))
            )
            assert changed, f"{model}_{switch}"


def test_the_stock_cases_count_their_pieces_as_used() -> None:
    used_after = read_fixture_array(_fresh_folder(), _record("seed_3_base_stock")["inputs_after"]["used"])
    assert used_after[:, 4].sum() > 0


def test_the_base_colours_cover_the_base_layers_only() -> None:
    assert _cases()["seed_0_no_base"].output.base_colours.shape[0] == 0
    assert _cases()["robot_own"].output.base_colours.shape[0] == 2


if __name__ == "__main__":
    support.run_tests(globals())
