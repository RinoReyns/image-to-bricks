"""cpp/tools/parity/assembly_fixtures.py: what Assembly, its scores and issues and analyse_graph give for edit scripts
on the golden models' pieces and for small scenes (parity_data/assembly), checked against the committed files and
against what the cases are meant to show. The golden pieces come from the committed golden packs. Needs trimesh."""

import os
import sys
from functools import cache
from pathlib import Path
from typing import Any

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.assembly_fixtures import (
    ASSEMBLY_FOLDER_NAME,
    ASSEMBLY_FUNCTION,
    KIND_CODES,
    NO_RESULT,
    SCRIPT_STEPS,
    cases,
    write_assembly_fixtures,
)
from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.stock import Stock

PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
COMMITTED_ASSEMBLY = PARITY_DATA_DIR / ASSEMBLY_FOLDER_NAME


@cache
def _public_stock() -> Stock:
    with support.quiet_stdout():
        return Stock.from_csv(os.path.join(support.PUBLIC_FIXTURES_DIR, "stock.csv"))


@cache
def _cases() -> dict[str, Any]:
    return dict(cases(PARITY_DATA_DIR, _public_stock()))


@cache
def _fresh_folder() -> Path:
    destination = Path(support.make_temp_dir("assembly_fresh"))
    return write_assembly_fixtures(destination, PARITY_DATA_DIR, _public_stock())


def _record(name: str) -> dict[str, Any]:
    record: dict[str, Any] = read_stage_record(_fresh_folder(), name)
    return record


def _output_array(name: str, field: str) -> NDArray[Any]:
    return read_fixture_array(_fresh_folder(), _record(name)["output"][field])


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_ASSEMBLY, _fresh_folder()) == [], (
        "cpp/tests/parity_data/assembly is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = Path(support.make_temp_dir("assembly_second"))
    write_assembly_fixtures(second, PARITY_DATA_DIR, _public_stock())
    assert describe_stale_fixtures(_fresh_folder(), second / ASSEMBLY_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(_cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_case_is_an_edit_script() -> None:
    assert {case.function for case in _cases().values()} == {ASSEMBLY_FUNCTION}


def test_a_final_case_names_its_pieces_instead_of_copying_them() -> None:
    inputs = _record("robot_final")["inputs"]
    assert set(inputs) == {"golden_case", "stage", "script"}


def test_the_golden_scripts_use_every_operation_and_change_the_scores() -> None:
    for name in ("robot_final", "frog_figure", "bear_figure"):
        script = read_fixture_array(_fresh_folder(), _record(name)["inputs"]["script"])
        assert len(script) == SCRIPT_STEPS, name
        assert set(script[:, 0].tolist()) == set(range(7)), name
        steps = _output_array(name, "steps")
        assert (steps[:, 0] != NO_RESULT).any(), name
        assert len({tuple(row) for row in steps[:, 1:].tolist()}) > 1, name


def test_the_scenes_show_every_issue_kind_and_a_bridge() -> None:
    kinds: set[int] = set()
    for name in ("equal_sides", "footings", "two_equal_parts", "brick_and_loose_pair"):
        issues = _output_array(name, "issues")
        kinds |= set(issues[:, 1].tolist())
    assert kinds == set(KIND_CODES.values())
    assert len(_output_array("equal_sides", "bridges")) > 0


def test_the_main_part_of_two_equal_parts_is_the_first() -> None:
    output = _cases()["two_equal_parts"].output
    assert output.main_component == 0
    assert np.array_equal(output.live_components[:, 1], [2, 2])


def test_the_scores_at_the_end_are_one_row_per_hang_min() -> None:
    for name, case in _cases().items():
        assert case.output.final_scores.shape == (3, 11), name


def test_every_issue_lists_as_many_extra_pieces_as_it_says() -> None:
    for name, case in _cases().items():
        assert int(case.output.issues[:, 3].sum()) == len(case.output.issue_extras), name


if __name__ == "__main__":
    support.run_tests(globals())
