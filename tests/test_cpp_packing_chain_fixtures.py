"""cpp/tools/parity/packing_chain_fixtures.py: the cells, settings and stand optimize_brick_placement got in the
option sets of the refactor's diff scripts, and the pieces after the accents (parity_data/packing_chain), checked
against the committed files and against what the cases are meant to cover. Needs trimesh."""

import os
import sys
from functools import cache
from pathlib import Path
from typing import Any

import numpy as np
import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.packing_chain_fixtures import OPTION_SETS, PACKING_CHAIN_FOLDER_NAME, cases, changed_options
from parity.placement_fixtures import write_records

from image_to_bricks.options import BuildOptions, PackingOptions
from image_to_bricks.stock import Stock

COMMITTED_PACKING_CHAIN = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / PACKING_CHAIN_FOLDER_NAME
NOTCH = 7  # column of a piece row
OPTION_SET_COUNT = 9  # run_diff.py 3, run_diff_extra.py 5, the hand-built base of P6.4


@cache
def _public_stock() -> Stock:
    with support.quiet_stdout():
        return Stock.from_csv(os.path.join(support.PUBLIC_FIXTURES_DIR, "stock.csv"))


@cache
def _cases() -> dict[str, Any]:
    return dict(cases(_public_stock()))


@cache
def _fresh_folder() -> Path:
    destination = Path(support.make_temp_dir("packing_chain_fresh"))
    return write_records(destination / PACKING_CHAIN_FOLDER_NAME, _cases())


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_PACKING_CHAIN, _fresh_folder()) == [], (
        "cpp/tests/parity_data/packing_chain is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_every_option_set_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limits() -> None:
    folder = _fresh_folder()
    assert len(OPTION_SETS) == OPTION_SET_COUNT
    assert read_pack(folder).case_names == sorted(OPTION_SETS)
    text = (folder / PACK_FILE_NAME).read_bytes()
    assert b"\r" not in text
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_only_changed_settings_are_stored() -> None:
    assert changed_options(BuildOptions()) == ()
    options = BuildOptions(packing=PackingOptions(merge_plates=True))
    assert changed_options(options)._asdict() == {"packing": ((("merge_plates", True),))}


def test_the_option_sets_cover_every_pass_the_stand_kinds_and_the_accents() -> None:
    options = {name: case.inputs["options"]._asdict() for name, case in _cases().items()}
    assert any("anchor_floating" in dict(value.get("packing", ())) for value in options.values())
    assert any("merge_plates" in dict(value.get("packing", ())) for value in options.values())
    assert any(dict(value.get("repair", ())).get("use_l_pieces") for value in options.values())
    assert any(dict(value.get("repair", ())).get("tie_repair") is False for value in options.values())
    assert "layered" in dict(options["layered_sparse_fill"]["base"])
    assert "stand_grid" in _cases()["layered_sparse_fill"].inputs
    assert "accents" in dict(options["base_repair_extras"]["colour"])
    assert all("base_layers" not in _cases()[name].inputs for name in ("shape_colour_extras", "anchor1_no_base"))


def test_the_l_pass_places_l_pieces() -> None:
    pieces = _cases()["base_repair_extras"].output
    assert np.count_nonzero(pieces[:, NOTCH] >= 0) > 0


if __name__ == "__main__":
    support.run_tests(globals())
