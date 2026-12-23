"""cpp/tools/parity: the model file of the C++ port (model_json.py) and compare_builds.py, on synthetic models and on
the final models recorded in cpp/tests/parity_data (no mesh library needed).

    python tests/test_cpp_model_json.py                   run the tests
    python tests/test_cpp_model_json.py --update-example  rewrite tests/fixtures/public/model_json_example.json (only
                                                          after changing the file format; the C++ test reads it too)
"""

import copy
import dataclasses
import json
import os
import sys
from pathlib import Path

import numpy as np
import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.compare_builds import EXIT_DIFFERENT, EXIT_EQUAL, EXIT_UNREADABLE, compare_model_with_case, main
from parity.fixture_pack import FixturePackWriter, read_pack
from parity.model_json import model_from_json_text, model_to_json_text
from parity.stage_encoding import read_stage_record
from parity.stage_model import BUILD_MODEL_STAGE_NAME, MODEL_FILE_NAME, load_final_model, write_final_model_file

from image_to_bricks.model import LegoModel, PlacedBrick

UPDATE_EXAMPLE_FLAG = "--update-example"
EXAMPLE_PATH = Path(support.PUBLIC_FIXTURES_DIR) / "model_json_example.json"
PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
GOLDEN_CASE_NAMES = ("robot", "frog", "bear")


def make_example_model() -> LegoModel:
    """The model of the example file; cpp/tests/unit/model_json_test.cpp builds the same one by hand."""
    grid = np.array([[[1, 1, 1], [1, 1, 0]], [[0, 1, 1], [0, 1, 0]]], dtype=bool)
    bricks = [
        PlacedBrick(x=0, y=0, z=0, w=3, d=1, h_plates=1, color=3),
        PlacedBrick(x=0, y=1, z=0, w=2, d=1, h_plates=1, color=5),
        PlacedBrick(x=1, y=0, z=1, w=2, d=2, h_plates=1, color=7, notch=2),
    ]
    return LegoModel(
        grid=grid, bricks=bricks, base_layers=1, base_color=3, base_margin=2, accents=[(1, 0, 1, "tête")], front="-y"
    )


def load_model_from_stage_fixture(case_name: str) -> LegoModel:
    """The final model that the Python pipeline recorded for a golden case (stage build_model)."""
    return load_final_model(PARITY_DATA_DIR / case_name)


def test_example_file_is_what_the_writer_writes() -> None:
    expected_text = EXAMPLE_PATH.read_text(encoding="utf-8").replace("\r\n", "\n")
    assert model_to_json_text(make_example_model()) == expected_text, (
        f"{EXAMPLE_PATH.name} is out of date: run python tests/test_cpp_model_json.py {UPDATE_EXAMPLE_FLAG}"
    )


def test_model_survives_being_written_and_read() -> None:
    model = make_example_model()
    read_back = model_from_json_text(model_to_json_text(model))
    assert support.fingerprint_model(read_back) == support.fingerprint_model(model)
    assert read_back.bricks == model.bricks
    assert read_back.accents == model.accents


def test_model_without_base_colour_and_front_survives() -> None:
    model = dataclasses.replace(make_example_model(), base_color=None, front=None, accents=[])
    text = model_to_json_text(model)
    assert '"base_color": null' in text
    assert support.fingerprint_model(model_from_json_text(text)) == support.fingerprint_model(model)


def test_grid_is_written_as_layers_of_rows_of_zeros_and_ones() -> None:
    document = json.loads(model_to_json_text(make_example_model()))
    assert document["grid"] == [["111", "110"], ["011", "010"]]
    assert document["grid_shape"] == [2, 2, 3]


def _assert_refused(text: str, reason: str) -> None:
    try:
        model_from_json_text(text)
    except (ValueError, KeyError):
        return
    raise AssertionError(f"accepted a model file that {reason}")


def test_files_that_do_not_fit_are_refused() -> None:
    text = model_to_json_text(make_example_model())
    _assert_refused(text.replace('"format_version": 1', '"format_version": 2'), "has another format version")
    _assert_refused(text.replace('"111"', '"11"'), "has a grid row that is too short")
    _assert_refused(text.replace('"111"', '"112"'), "has a grid cell that is not 0 or 1")
    _assert_refused(text.replace('"base_margin"', '"base_margins"'), "lacks a key")
    _assert_refused("{", "is not JSON")


def test_final_models_of_the_golden_cases_have_the_golden_fingerprint() -> None:
    for case_name in GOLDEN_CASE_NAMES:
        model = load_model_from_stage_fixture(case_name)
        problems = compare_model_with_case(model, case_name, Path(support.PUBLIC_FIXTURES_DIR))
        assert problems == [], f"{case_name}: {problems}"
        support.assert_pieces_cover_grid_exactly(model)


def test_final_models_of_the_golden_cases_keep_their_fingerprint_through_the_model_file() -> None:
    for case_name in GOLDEN_CASE_NAMES:
        model = load_model_from_stage_fixture(case_name)
        read_back = model_from_json_text(model_to_json_text(model))
        assert support.fingerprint_model(read_back) == support.fingerprint_model(model), case_name


def test_committed_model_files_are_what_the_writer_writes_for_the_recorded_models() -> None:
    for case_name in GOLDEN_CASE_NAMES:
        committed = (PARITY_DATA_DIR / case_name / MODEL_FILE_NAME).read_bytes()
        assert committed == model_to_json_text(load_model_from_stage_fixture(case_name)).encode("utf-8"), (
            f"{case_name}/{MODEL_FILE_NAME} is stale: run python cpp/tools/parity/make_stage_fixtures.py"
        )


def test_committed_model_files_have_the_golden_fingerprint() -> None:
    for case_name in GOLDEN_CASE_NAMES:
        model = model_from_json_text((PARITY_DATA_DIR / case_name / MODEL_FILE_NAME).read_text(encoding="utf-8"))
        problems = compare_model_with_case(model, case_name, Path(support.PUBLIC_FIXTURES_DIR))
        assert problems == [], f"{case_name}: {problems}"


def _copy_stage_fixture_of_robot(base_margin: int | None = None) -> Path:
    """A pack with the stage build_model of the robot (only the grid of its output as an array), optionally with
    another base margin."""
    case_dir = Path(support.make_temp_dir("stage_model")) / "robot"
    case_dir.mkdir()
    source = read_pack(PARITY_DATA_DIR / "robot")
    record = copy.deepcopy(source.record_by_case[BUILD_MODEL_STAGE_NAME])
    grid_entry = record["output"]["grid"]
    if base_margin is not None:
        record["output"]["base_margin"] = base_margin
    writer = FixturePackWriter(case_dir)
    writer.add_array(grid_entry["array"], source.read_array(grid_entry).tobytes())
    writer.add_case(BUILD_MODEL_STAGE_NAME, record)
    writer.finish()
    return case_dir


def test_model_file_is_written_next_to_the_stage_with_lf_line_ends_and_one_final_newline() -> None:
    case_dir = _copy_stage_fixture_of_robot()
    path = write_final_model_file(case_dir)
    content = path.read_bytes()
    assert path == case_dir / MODEL_FILE_NAME
    assert content == (PARITY_DATA_DIR / "robot" / MODEL_FILE_NAME).read_bytes()
    assert b"\r" not in content
    assert content.endswith(b"}\n")
    assert not content.endswith(b"\n\n")


def test_model_file_follows_the_stage_it_is_written_from() -> None:
    recorded_margin = read_stage_record(PARITY_DATA_DIR / "robot", BUILD_MODEL_STAGE_NAME)["output"]["base_margin"]
    case_dir = _copy_stage_fixture_of_robot(base_margin=recorded_margin + 1)
    assert write_final_model_file(case_dir).read_bytes() != (PARITY_DATA_DIR / "robot" / MODEL_FILE_NAME).read_bytes()


def test_a_moved_piece_is_reported_as_a_different_fingerprint() -> None:
    model = load_model_from_stage_fixture("robot")
    model.bricks[0] = dataclasses.replace(model.bricks[0], x=model.bricks[0].x + 1)
    problems = compare_model_with_case(model, "robot", Path(support.PUBLIC_FIXTURES_DIR))
    assert [problem.split(":")[0] for problem in problems] == ["fingerprint"]


def test_a_changed_piece_size_is_reported_as_a_different_inventory() -> None:
    model = load_model_from_stage_fixture("robot")
    model.bricks.pop()
    problems = compare_model_with_case(model, "robot", Path(support.PUBLIC_FIXTURES_DIR))
    assert [problem.split(" ")[0].rstrip(":") for problem in problems] == ["fingerprint", "inventory"]


def _write_model_file(model: LegoModel) -> Path:
    path = Path(support.make_temp_dir("model_json")) / "model.json"
    path.write_text(model_to_json_text(model), encoding="utf-8")
    return path


def test_command_line_exit_codes() -> None:
    model = load_model_from_stage_fixture("robot")
    assert main([str(_write_model_file(model)), "--case", "robot"]) == EXIT_EQUAL
    model.bricks[0] = dataclasses.replace(model.bricks[0], y=model.bricks[0].y + 1)
    assert main([str(_write_model_file(model)), "--case", "robot"]) == EXIT_DIFFERENT
    unreadable = Path(support.make_temp_dir("model_json")) / "model.json"
    unreadable.write_text("not json", encoding="utf-8")
    assert main([str(unreadable), "--case", "robot"]) == EXIT_UNREADABLE
    assert main([str(unreadable.with_name("missing.json")), "--case", "robot"]) == EXIT_UNREADABLE


if __name__ == "__main__":
    if UPDATE_EXAMPLE_FLAG in sys.argv:
        EXAMPLE_PATH.write_text(model_to_json_text(make_example_model()), encoding="utf-8", newline="\n")
        print(f"wrote {EXAMPLE_PATH}")
    else:
        support.run_tests(globals())
