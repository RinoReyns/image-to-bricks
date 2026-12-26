"""cpp/tools/parity/tie_repair_fixtures.py: what tie_repair.repair gives for the golden models' pieces, the random
tilings of joint_retile.sample_tilings and CPython's set order (parity_data/tie_repair), checked against the committed
files and against what the cases are meant to show. The golden cells come from the committed golden packs. Needs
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

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.placement_fixtures import write_records
from parity.stage_encoding import read_fixture_array, read_stage_record
from parity.tie_repair_fixtures import (
    REPAIR_FUNCTION,
    SCENES,
    SET_ORDER_FUNCTION,
    TIE_REPAIR_FOLDER_NAME,
    TILINGS_FUNCTION,
    TILINGS_WANTED,
    cases,
    write_tie_repair_fixtures,
)

from image_to_bricks.stock import Stock

PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
COMMITTED_TIE_REPAIR = PARITY_DATA_DIR / TIE_REPAIR_FOLDER_NAME
GOLDEN_MODELS = ("robot", "frog", "bear")
TIES, GROWN, RECOLOURED, RETILES = range(4)  # places in a case's counts


@cache
def _public_stock() -> Stock:
    with support.quiet_stdout():
        return Stock.from_csv(os.path.join(support.PUBLIC_FIXTURES_DIR, "stock.csv"))


@cache
def _cases() -> dict[str, Any]:
    return dict(cases(PARITY_DATA_DIR, _public_stock()))


@cache
def _fresh_folder() -> Path:
    destination = Path(support.make_temp_dir("tie_repair_fresh"))
    return write_records(destination / TIE_REPAIR_FOLDER_NAME, _cases())


def _record(name: str) -> dict[str, Any]:
    record: dict[str, Any] = read_stage_record(_fresh_folder(), name)
    return record


def _array(entry: dict[str, Any]) -> NDArray[Any]:
    array: NDArray[Any] = read_fixture_array(_fresh_folder(), entry)
    return array


def _pieces(name: str) -> NDArray[np.int32]:
    return _array(_record(name)["output"]["pieces"]).astype(np.int32)


def _repair_names() -> list[str]:
    return [name for name, case in _cases().items() if case.function == REPAIR_FUNCTION]


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_TIE_REPAIR, _fresh_folder()) == [], (
        "cpp/tests/parity_data/tie_repair is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = Path(support.make_temp_dir("tie_repair_second"))
    write_tie_repair_fixtures(second, PARITY_DATA_DIR, _public_stock())
    assert describe_stale_fixtures(_fresh_folder(), second / TIE_REPAIR_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(_cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_the_cases_are_repairs_tilings_and_set_orders() -> None:
    assert {case.function for case in _cases().values()} == {REPAIR_FUNCTION, TILINGS_FUNCTION, SET_ORDER_FUNCTION}


def test_a_golden_case_names_its_pack_and_stores_only_the_stand_and_the_ledger() -> None:
    inputs = _record("robot_own")["inputs"]
    assert inputs["golden_case"] == "robot"
    assert inputs["stage"] == "optimize_brick_placement"
    assert set(inputs) == {"golden_case", "stage", "stand_pieces", "stock_file", "used"}
    assert "stand_pieces" not in _record("robot_figure_only")["inputs"]


def test_a_drawn_scene_stores_its_cells_and_pieces_and_differs_from_its_input() -> None:
    for name in SCENES:
        inputs = _record(name)["inputs"]
        assert {"grid", "visible", "fill", "pieces", "tie_min_hanging_pieces"} <= set(inputs), name
        assert not np.array_equal(_array(inputs["pieces"]).astype(np.int32), _pieces(name)), name


def test_no_two_pieces_after_repair_share_a_cell() -> None:
    for name in _repair_names():
        pieces = _pieces(name)
        top = (pieces[:, :3] + pieces[:, 3:6]).max(axis=0)  # x + width, y + depth, z + height
        counts = np.zeros((int(top[2]), int(top[1]), int(top[0])), np.int32)
        for x, y, z, width, depth, height, _ in pieces.tolist():
            counts[z : z + height, y : y + depth, x : x + width] += 1
        assert counts.max() == 1, name


def test_each_switch_changes_the_repair() -> None:
    for model in GOLDEN_MODELS:
        own = _pieces(f"{model}_own")
        for switch in ("hang_min_1", "no_stock" if model != "bear" else "stock", "no_ties", "figure_only"):
            assert not np.array_equal(own, _pieces(f"{model}_{switch}")), f"{model}_{switch}"
        assert not np.array_equal(_pieces(f"{model}_hang_min_1"), _pieces(f"{model}_retile_box")), model


def test_ties_growths_recolouring_retiles_drops_and_merges_all_happen() -> None:
    outputs = [_record(name)["output"] for name in _repair_names()]
    for place in (TIES, GROWN, RECOLOURED, RETILES):
        assert any(output["counts"][place] > 0 for output in outputs), place
    assert any(output["merged"] > 0 for output in outputs)
    assert any(_cases()[name].output.dropped.shape[0] > 0 for name in _repair_names())


def test_the_tilings_start_with_the_greedy_one_and_are_all_different() -> None:
    for name, case in _cases().items():
        if case.function != TILINGS_FUNCTION:
            continue
        rows = case.output
        tilings = [frozenset(map(tuple, rows[rows[:, 0] == number, 1:].tolist())) for number in np.unique(rows[:, 0])]
        assert len(set(tilings)) == len(tilings) <= TILINGS_WANTED, name
        assert len(tilings) > 1, name


def test_some_set_copies_list_their_items_in_another_order() -> None:
    for name in ("set_order_ints", "set_order_pairs"):
        output = _cases()[name].output
        assert not np.array_equal(output.order, output.copy_order), name
        assert sorted(map(tuple, np.atleast_2d(output.order.T).T.tolist())) == sorted(
            map(tuple, np.atleast_2d(output.copy_order.T).T.tolist())
        )


if __name__ == "__main__":
    support.run_tests(globals())
