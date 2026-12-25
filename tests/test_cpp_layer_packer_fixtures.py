"""cpp/tools/parity/layer_packer_fixtures.py: what layer_packer.py gives for the synthetic layers and the layers of the
golden models (parity_data/layer_packer), checked against the committed files and against what the cases are meant to
show. The golden layers come from the committed golden packs. Needs trimesh."""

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
from parity.layer_packer_fixtures import (
    BAND_FUNCTION,
    CHAIN_FUNCTION,
    HARMONIZE_FUNCTION,
    LAYER_PACKER_FOLDER_NAME,
    NO_COLOUR,
    PACK_FUNCTION,
    cases,
    write_layer_packer_fixtures,
)
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.stock import Stock

PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
COMMITTED_LAYER_PACKER = PARITY_DATA_DIR / LAYER_PACKER_FOLDER_NAME


@cache
def _public_stock() -> Stock:
    with support.quiet_stdout():
        return Stock.from_csv(os.path.join(support.PUBLIC_FIXTURES_DIR, "stock.csv"))


@cache
def _fresh_folder() -> Path:
    destination = Path(support.make_temp_dir("layer_packer_fresh"))
    return write_layer_packer_fixtures(destination, PARITY_DATA_DIR, _public_stock())


def _record(name: str) -> dict[str, Any]:
    record: dict[str, Any] = read_stage_record(_fresh_folder(), name)
    return record


def _array(entry: dict[str, Any]) -> NDArray[Any]:
    return read_fixture_array(_fresh_folder(), entry)


def _pieces(name: str) -> NDArray[np.int32]:
    pieces: NDArray[np.int32] = _array(_record(name)["output"]).astype(np.int32)
    return pieces


def _covered_cells(name: str) -> int:
    return int((_pieces(name)[:, 2] * _pieces(name)[:, 3]).sum())


def _layer_cells(name: str) -> int:
    return int(_array(_record(name)["inputs"]["layer"]).sum())


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_LAYER_PACKER, _fresh_folder()) == [], (
        "cpp/tests/parity_data/layer_packer is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = Path(support.make_temp_dir("layer_packer_second"))
    write_layer_packer_fixtures(second, PARITY_DATA_DIR, _public_stock())
    assert describe_stale_fixtures(_fresh_folder(), second / LAYER_PACKER_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(cases(PARITY_DATA_DIR, _public_stock()))
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    functions = {case.function for case in cases(PARITY_DATA_DIR, _public_stock()).values()}
    assert functions == {PACK_FUNCTION, CHAIN_FUNCTION, BAND_FUNCTION, HARMONIZE_FUNCTION}


def test_without_stock_or_with_buying_every_cell_is_covered() -> None:
    for name in (
        "seed_0_plain",
        "seed_3_thin_phase_1_2_over_seed_9",
        "stock_fresh_buy_fallback_grid_seed_0",
    ):
        assert _covered_cells(name) == _layer_cells(name), name


def test_without_buying_some_cells_stay_uncovered() -> None:
    assert _covered_cells("stock_fresh_never_fallback_none_seed_0") < _layer_cells(
        "stock_fresh_never_fallback_none_seed_0"
    )
    assert _covered_cells("runs_out_never") < _layer_cells("runs_out_never")


def test_hidden_cells_without_an_owned_piece_or_fallback_get_no_colour() -> None:
    assert (_pieces("hidden_tie_buy")[:, 4] == NO_COLOUR).any()
    assert (_pieces("hidden_buy_fallback_int")[:, 4] != NO_COLOUR).all()


def test_the_guards_and_the_layer_below_change_the_packing() -> None:
    plain = _pieces("seed_1_plain")
    for other in ("seed_1_thin", "seed_1_phase_2_1", "seed_1_flipped", "seed_1_plain_over_seed_9"):
        assert not np.array_equal(plain, _pieces(other)), other


def test_a_golden_chain_covers_every_cell_of_its_model_and_names_its_inputs() -> None:
    record = _record("robot_layers")
    assert record["inputs"] == {"golden_case": "robot", "stage": "optimize_brick_placement"}
    pieces = _pieces("robot_layers")
    grid = read_fixture_array(
        PARITY_DATA_DIR / "robot",
        read_stage_record(PARITY_DATA_DIR / "robot", "optimize_brick_placement")["inputs"]["cells"]["grid"],
    )
    assert int((pieces[:, 3] * pieces[:, 4]).sum()) == int(grid.sum())
    assert set(pieces[:, 0].tolist()) == set(np.flatnonzero(grid.any(axis=(1, 2))).tolist())


def test_the_stock_chain_takes_every_coloured_piece_from_the_stock() -> None:
    used_after = _array(_record("robot_stock_buy_layers")["inputs_after"]["used"])
    coloured_pieces = int((_pieces("robot_stock_buy_layers")[:, 5] != NO_COLOUR).sum())
    assert coloured_pieces > 0
    assert used_after[:, 4].sum() == coloured_pieces


def test_harmonize_changes_some_columns() -> None:
    record = _record("harmonize_seed_0")
    assert not np.array_equal(_array(record["inputs"]["colours"]), _array(record["output"]))


if __name__ == "__main__":
    support.run_tests(globals())
