"""cpp/tools/parity/build_order_fixtures.py: what build_order.plan_build and owned_layers give for the golden models'
pieces, the pieces of the option sets of the P5 chain and the hand-built scenes (parity_data/build_order), checked
against the committed files and against what the cases are meant to show. The golden and chain pieces come from the
committed packs. Needs trimesh."""

import os
import sys
from functools import cache
from pathlib import Path
from typing import Any

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.build_order_fixtures import (
    BUILD_ORDER_FOLDER_NAME,
    GOLDEN_MODELS,
    cases,
    write_build_order_fixtures,
)
from parity.build_order_scenes import SCENES
from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.packing_chain_fixtures import PACKING_CHAIN_FOLDER_NAME
from parity.placement_fixtures import write_records
from parity.stage_encoding import read_stage_record

from image_to_bricks.stock import Stock

PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
COMMITTED_BUILD_ORDER = PARITY_DATA_DIR / BUILD_ORDER_FOLDER_NAME
JOIN_LAYER, COLOUR_INDEX, IS_BLOCKED, IS_COMPACT = range(4)  # places in a row of `heads`


@cache
def _public_stock() -> Stock:
    with support.quiet_stdout():
        return Stock.from_csv(os.path.join(support.PUBLIC_FIXTURES_DIR, "stock.csv"))


@cache
def _cases() -> dict[str, Any]:
    return dict(cases(PARITY_DATA_DIR, _public_stock()))


@cache
def _fresh_folder() -> Path:
    destination = Path(support.make_temp_dir("build_order_fresh"))
    return write_records(destination / BUILD_ORDER_FOLDER_NAME, _cases())


def _record(name: str) -> dict[str, Any]:
    record: dict[str, Any] = read_stage_record(_fresh_folder(), name)
    return record


def _heads(name: str) -> list[list[int]]:
    flat = _record(name)["output"]["heads"]
    return [flat[start : start + 4] for start in range(0, len(flat), 4)]


def _chain_names() -> list[str]:
    return sorted(read_pack(PARITY_DATA_DIR / PACKING_CHAIN_FOLDER_NAME).case_names)


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_BUILD_ORDER, _fresh_folder()) == [], (
        "cpp/tests/parity_data/build_order is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = Path(support.make_temp_dir("build_order_second"))
    write_build_order_fixtures(second, PARITY_DATA_DIR, _public_stock())
    assert describe_stale_fixtures(_fresh_folder(), second / BUILD_ORDER_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(_cases())
    assert sorted(_cases()) == sorted([*GOLDEN_MODELS, *_chain_names(), *SCENES])
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_golden_and_chain_cases_name_their_pieces_instead_of_copying_them() -> None:
    for name in GOLDEN_MODELS:
        assert set(_record(name)["inputs"]) == {"golden", "stock_file"}, name
    for name in _chain_names():
        assert set(_record(name)["inputs"]) <= {"chain", "stock_file"}, name


def test_a_case_without_stock_has_no_owned_layers() -> None:
    for name in _chain_names():
        has_stock = "stock_file" in _record(name)["inputs"]
        assert ("owned" in _record(name)["output"]) is has_stock, name


def test_the_golden_builds_have_nested_blocked_and_compact_sub_assemblies() -> None:
    names = [name for model in GOLDEN_MODELS for name in _record(model)["output"]["names"]]
    assert any(name.count(".") >= 1 for name in names)
    rows = [row for model in GOLDEN_MODELS for row in _heads(model)[1:]]
    assert any(row[IS_BLOCKED] for row in rows)
    assert any(row[IS_COMPACT] for row in rows) and any(not row[IS_COMPACT] for row in rows)


def test_the_sub_assemblies_of_the_main_model_are_in_page_order() -> None:
    for model in GOLDEN_MODELS:
        names = _record(model)["output"]["names"]
        layers = [row[JOIN_LAYER] for name, row in zip(names, _heads(model), strict=True) if name and "." not in name]
        assert layers == sorted(layers) and layers, model


def test_the_scenes_reach_what_the_golden_builds_do_not() -> None:
    assert any(".1" in name for name in _record("nested_parts")["output"]["names"])
    assert [row[COLOUR_INDEX] for row in _heads("same_layer_units")[1:]] == [0, 1]
    assert _heads("blocked_unit")[1][IS_BLOCKED] == 1
    assert [row[IS_BLOCKED] for row in _heads("neighbouring_units")[1:]] == [0, 0]
    assert [row[JOIN_LAYER] for row in _heads("neighbouring_units")[1:]] == [4, 4]
    assert _record("floating_plate")["output"]["floating"][0] > 0
    output = _record("three_parts_two_clamps")["output"]
    assert output["names"] == ["", "S1"] and output["joining"] == [0, 2, 7, 8]  # the clamps, the first group's first
    assert len(_record("shared_clamp")["output"]["names"]) == 2  # two hanging pieces, one sub-assembly


def test_only_the_scenes_and_the_golden_builds_store_the_kinds_to_buy() -> None:
    with_kinds = {name for name in _cases() if "kinds" in _record(name)["output"]}
    assert with_kinds == {*GOLDEN_MODELS, *SCENES}


if __name__ == "__main__":
    support.run_tests(globals())
