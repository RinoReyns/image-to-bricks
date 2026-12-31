"""cpp/tools/parity/option_defaults.py: the defaults of the build options as a parity fixture (option_defaults.json),
checked against the committed file and the dataclasses of options.py (no mesh library needed)."""

import dataclasses
import json
import os
import sys
from pathlib import Path
from typing import Any

import numpy as np
import support

support.stub_mesh_libraries()
sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.option_defaults import (
    OPTION_DEFAULTS_FILE_NAME,
    encode_option_values,
    option_defaults_text,
    write_option_defaults_file,
)

from image_to_bricks.base.base_packer import LayeredBaseOptions
from image_to_bricks.options import Accent, BuildOptions, VoxelOptions

COMMITTED_FILE = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / OPTION_DEFAULTS_FILE_NAME


def _dump() -> dict[str, Any]:
    dump: dict[str, Any] = json.loads(option_defaults_text())
    return dump


def test_committed_file_is_what_the_tool_writes() -> None:
    committed = COMMITTED_FILE.read_text(encoding="utf-8").replace("\r\n", "\n")
    assert committed == option_defaults_text(), (
        "cpp/tests/parity_data/option_defaults.json is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_every_group_and_field_of_the_options_is_in_the_dump() -> None:
    build_options = _dump()["build_options"]
    defaults = BuildOptions()
    assert list(build_options) == [group.name for group in dataclasses.fields(defaults)]
    for group in dataclasses.fields(defaults):
        field_names = [field.name for field in dataclasses.fields(getattr(defaults, group.name))]
        assert list(build_options[group.name]) == field_names, group.name


def test_defaults_are_written_with_their_values() -> None:
    build_options = _dump()["build_options"]
    assert build_options["voxel"]["threshold"] == 0.4
    assert build_options["voxel"]["thin_threshold"] == 0.2
    assert build_options["colour"]["max_colours"] == 8
    assert build_options["base"]["min_tip_angle_degrees"] == 15.0
    assert build_options["base"]["shape"] == "rect"
    assert build_options["shape"]["front"] is None
    assert build_options["colour"]["colour_alias"] == {"pairs": []}


def test_layered_base_defaults_are_in_the_dump_because_build_options_never_reach_them() -> None:
    assert _dump()["build_options"]["base"]["layered"] is None
    layered = _dump()["layered_base_options"]
    assert layered["hidden_layers"] == 0
    assert layered["tie_every"] == 4
    assert layered["max_plate"] == [16, 16]
    assert layered["buy_sizes"][0] == [8, 2]
    assert len(layered["buy_sizes"]) == len(LayeredBaseOptions(hidden_layers=0).buy_sizes)
    assert layered["min_bridged"] == 0.75


def test_boxes_dicts_and_named_tuples_have_the_stage_fixture_form() -> None:
    options = BuildOptions()
    options = dataclasses.replace(
        options,
        voxel=VoxelOptions(box=(slice(1, 2), slice(3, 4), slice(5, 6))),
        colour=dataclasses.replace(
            options.colour,
            colour_alias={3: 23},
            missing_rgb=(1, 2, 3),
            accents=[Accent((slice(0, 1), slice(0, 1), slice(0, 1)), 25, 1, 2, "buckle", None)],
        ),
    )
    encoded: Any = encode_option_values(options)
    assert encoded["voxel"]["box"] == [{"slice": [1, 2, None]}, {"slice": [3, 4, None]}, {"slice": [5, 6, None]}]
    assert encoded["colour"]["colour_alias"] == {"pairs": [[3, 23]]}
    assert encoded["colour"]["missing_rgb"] == [1, 2, 3]
    assert encoded["colour"]["accents"][0]["note"] == "buckle"
    assert encoded["colour"]["accents"][0]["only_colour_id"] is None


def test_an_array_in_the_options_is_refused() -> None:
    try:
        encode_option_values(VoxelOptions(box_threshold=np.zeros(2)))  # type: ignore[arg-type]
    except TypeError as error:
        assert "arrays" in str(error)
    else:
        raise AssertionError("an array in the options was written")


def test_file_is_written_next_to_the_cases_with_lf_line_ends() -> None:
    folder = Path(support.make_temp_dir("option_defaults"))
    path = write_option_defaults_file(folder)
    assert path == folder / OPTION_DEFAULTS_FILE_NAME
    content = path.read_bytes()
    assert content == option_defaults_text().encode("utf-8")
    assert b"\r" not in content
    assert content.endswith(b"}\n")


def test_check_finds_a_stale_or_missing_defaults_file() -> None:
    fresh = Path(support.make_temp_dir("option_defaults_fresh"))
    write_option_defaults_file(fresh)
    committed = Path(support.make_temp_dir("option_defaults_committed"))
    assert describe_stale_fixtures(committed, fresh) == [f"missing (not committed): {OPTION_DEFAULTS_FILE_NAME}"]
    (committed / OPTION_DEFAULTS_FILE_NAME).write_text('{"build_options": {}}\n', encoding="utf-8")
    assert [line.split("\n")[0] for line in describe_stale_fixtures(committed, fresh)] == [
        f"differs: {OPTION_DEFAULTS_FILE_NAME}"
    ]
    write_option_defaults_file(committed)
    assert describe_stale_fixtures(committed, fresh) == []


if __name__ == "__main__":
    support.run_tests(globals())
