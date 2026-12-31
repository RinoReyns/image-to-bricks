"""cpp/tools/parity: how stage values are written as fixtures, how a folder of them is packed, what the recording
wrappers record and how stale fixtures are found, on synthetic data (no mesh library needed)."""

import json
import os
import sys
import types
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path
from typing import Any, NamedTuple

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import (
    ARRAY_ALIGNMENT_BYTES,
    BLOB_FILE_NAME_TEMPLATE,
    MAX_FIXTURE_FILE_BYTES,
    PACK_FILE_NAME,
    FixturePackWriter,
    read_pack,
)
from parity.stage_encoding import FixtureEncoder, read_fixture_array, read_stage_record
from parity.stage_recording import StageRecorder

from image_to_bricks.model import PlacedBrick
from image_to_bricks.stock import Stock, make_key


class Zone(NamedTuple):
    """A NamedTuple like options.BaseZone."""

    side: str
    size: float


@dataclass
class Settings:
    """A dataclass holding NamedTuples and slices."""

    zones: list[Zone]
    box: tuple[slice, slice]


def _new_encoder(placeholder_by_folder: dict[str, str] | None = None) -> FixtureEncoder:
    return FixtureEncoder(FixturePackWriter(Path(support.make_temp_dir("fixtures"))), placeholder_by_folder or {})


def _folder_of(encoder: FixtureEncoder) -> Path:
    """The folder of the encoder's pack, with the pack written."""
    encoder.pack.finish()
    return encoder.pack.folder


def test_array_is_stored_raw_with_shape_and_dtype() -> None:
    encoder = _new_encoder()
    grid = np.arange(24, dtype=np.int32).reshape(2, 3, 4).transpose(2, 0, 1)
    entry: Any = encoder.encode(grid, "stage.out")
    assert entry == {"array": "stage.out", "dtype": "int32", "shape": [4, 2, 3]}
    assert np.array_equal(read_fixture_array(_folder_of(encoder), entry), grid)


def test_big_endian_array_is_stored_little_endian() -> None:
    encoder = _new_encoder()
    entry: Any = encoder.encode(np.array([1, 2], dtype=">i4"), "stage.out")
    folder = _folder_of(encoder)
    assert (folder / BLOB_FILE_NAME_TEMPLATE.format(0)).read_bytes() == b"\x01\0\0\0\x02\0\0\0"
    assert read_fixture_array(folder, entry).tolist() == [1, 2]


def test_equal_arrays_are_stored_once() -> None:
    encoder = _new_encoder()
    first: Any = encoder.encode(np.ones(3), "first.out")
    second: Any = encoder.encode(np.ones(3), "second.in.grid")
    other_dtype: Any = encoder.encode(np.ones(3, np.float32), "third.out")
    assert second["array"] == first["array"]
    assert other_dtype["array"] == "third.out"
    assert sorted(read_pack(_folder_of(encoder)).location_by_array) == ["first.out", "third.out"]


def test_dataclasses_named_tuples_and_slices_keep_their_names() -> None:
    settings = Settings([Zone("left", 2.5)], (slice(1, 4), slice(None, 2)))
    assert _new_encoder().encode(settings, "stage.in") == {
        "zones": [{"side": "left", "size": 2.5}],
        "box": [{"slice": [1, 4, None]}, {"slice": [None, 2, None]}],
    }


def test_dict_keeps_insertion_order_and_set_is_sorted() -> None:
    encoder = _new_encoder()
    assert encoder.encode({5: "b", 1: "a"}, "stage.in") == {"pairs": [[5, "b"], [1, "a"]]}
    assert encoder.encode({3, 1, 2}, "stage.in") == [1, 2, 3]


def test_numpy_scalars_and_non_finite_floats() -> None:
    assert _new_encoder().encode([np.int64(7), np.bool_(True), float("-inf")], "s") == [7, True, {"float": "-inf"}]


def test_pieces_and_stock_are_written_by_field() -> None:
    encoder = _new_encoder()
    piece: Any = encoder.encode(PlacedBrick(1, 2, 3, 4, 2, 1, 5), "s")
    assert piece["notch"] == -1
    key = make_key(1, 2, 4, 0)
    stock: Any = encoder.encode(Stock({key: 3}), "s")
    assert stock["have"] == {"pairs": [[list(key), 3]]}


def test_mesh_is_written_as_its_arrays() -> None:
    encoder = _new_encoder()
    mesh = types.SimpleNamespace(vertices=np.zeros((3, 3)), faces=np.array([[0, 1, 2]]))
    entry: Any = encoder.encode(mesh, "load.out")
    assert entry["faces"]["shape"] == [1, 3]
    assert entry["vertex_colours"] is None


def test_folders_of_this_computer_become_placeholders() -> None:
    folder = os.path.join("home", "someone", "build")
    encoder = _new_encoder({folder: "{outdir}"})
    assert encoder.encode(os.path.join(folder, "a.png"), "s") == "{outdir}/a.png"
    assert encoder.encode("unchanged", "s") == "unchanged"


def test_unknown_type_is_refused() -> None:
    try:
        _new_encoder().encode(object(), "stage.in.thing")
    except TypeError as error:
        assert "stage.in.thing" in str(error)
    else:
        raise AssertionError("an object without a fixture form was accepted")


def test_too_large_array_is_refused() -> None:
    try:
        _new_encoder().encode(np.zeros(MAX_FIXTURE_FILE_BYTES + 1, np.uint8), "stage.out")
    except ValueError as error:
        assert "stage.out" in str(error)
    else:
        raise AssertionError("a file too large to commit was written")


def _fill_first_cell(grid: NDArray[np.int32], value: int = 7) -> int:
    grid[0] = value
    return int(grid.sum())


def test_recorder_writes_inputs_changes_and_output_and_restores_the_function() -> None:
    original = _fill_first_cell
    encoder = _new_encoder()
    with StageRecorder(encoder).patched([(__name__, "_fill_first_cell")]):
        assert _fill_first_cell is not original
        assert _fill_first_cell(np.zeros(2, np.int32)) == 7
        _fill_first_cell(np.zeros(2, np.int32), value=1)
    assert _fill_first_cell is original
    folder = _folder_of(encoder)
    record = read_stage_record(folder, "_fill_first_cell")
    assert record["inputs"]["value"] == 7
    assert list(record["inputs_after"]) == ["grid"]
    assert read_fixture_array(folder, record["inputs"]["grid"]).tolist() == [0, 0]
    assert read_fixture_array(folder, record["inputs_after"]["grid"]).tolist() == [7, 0]
    assert record["output"] == 7
    assert read_pack(folder).case_names == ["_fill_first_cell", "_fill_first_cell_2"]


def _write_pack(arrays: dict[str, bytes], cases: dict[str, dict[str, object]] | None = None) -> Path:
    """A folder with a pack of the given arrays and cases (by default one case that names every array)."""
    writer = FixturePackWriter(Path(support.make_temp_dir("pack")))
    for name, content in arrays.items():
        writer.add_array(name, content)
    entries = {name: {"array": name, "dtype": "uint8", "shape": [len(content)]} for name, content in arrays.items()}
    for case, record in (
        cases or {"case": {"function": "f", "inputs": {}, "inputs_after": {}, "output": entries}}
    ).items():
        writer.add_case(case, record)
    writer.finish()
    return writer.folder


def test_pack_stores_arrays_in_name_order_at_aligned_offsets() -> None:
    folder = _write_pack({"b": b"123", "a": b"123456789", "c": b"x"})
    places = read_pack(folder).location_by_array
    assert [(name, places[name].offset, places[name].size) for name in sorted(places)] == [
        ("a", 0, 9),
        ("b", 16, 3),
        ("c", 24, 1),
    ]
    assert all(place.offset % ARRAY_ALIGNMENT_BYTES == 0 for place in places.values())
    assert (folder / BLOB_FILE_NAME_TEMPLATE.format(0)).read_bytes() == b"123456789" + bytes(7) + b"123" + bytes(
        5
    ) + b"x"


def test_pack_does_not_depend_on_the_order_of_recording() -> None:
    first = _write_pack({"a": b"1", "b": b"22"}, {"x": {"output": 1}, "y": {"output": 2}})
    second = _write_pack({"b": b"22", "a": b"1"}, {"y": {"output": 2}, "x": {"output": 1}})
    for file_name in (PACK_FILE_NAME, BLOB_FILE_NAME_TEMPLATE.format(0)):
        assert (first / file_name).read_bytes() == (second / file_name).read_bytes()


def test_pack_starts_a_new_blob_before_one_would_pass_the_size_limit() -> None:
    half = MAX_FIXTURE_FILE_BYTES // 2
    folder = _write_pack({"a": bytes(half), "b": bytes(half), "c": bytes(half)})
    places = read_pack(folder).location_by_array
    assert [places[name].file for name in ("a", "b", "c")] == ["arrays.0.bin", "arrays.0.bin", "arrays.1.bin"]
    assert places["c"].offset == 0
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_pack_text_has_lf_line_ends_and_one_line_per_array() -> None:
    text = (_write_pack({"a": b"1", "b": b"2"}) / PACK_FILE_NAME).read_bytes()
    assert b"\r" not in text
    assert text.endswith(b"\n")
    assert len([line for line in text.splitlines() if b'"offset"' in line]) == 2
    assert json.loads(text)["format"] == "itb-fixture-pack-1"


def _is_refused(action: Callable[[], object]) -> bool:
    try:
        action()
    except ValueError:
        return True
    return False


def test_pack_refuses_a_case_or_array_twice_and_values_that_are_not_json() -> None:
    writer = FixturePackWriter(Path(support.make_temp_dir("pack_twice")))
    writer.add_case("case", {"output": 1})
    writer.add_array("array", b"1")
    assert _is_refused(lambda: writer.add_case("case", {"output": 2}))
    assert _is_refused(lambda: writer.add_array("array", b"2"))
    assert _is_refused(lambda: writer.add_case("other", {"output": float("nan")}))


def _headlines(problems: list[str]) -> list[str]:
    """The first line of each problem (a plain file adds the lines where it differs)."""
    return [problem.split("\n")[0] for problem in problems]


def _write_tree(files: dict[str, bytes]) -> Path:
    root = Path(support.make_temp_dir("tree"))
    for name, content in files.items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_bytes(content)
    return root


def _write_pack_tree(arrays: dict[str, bytes], cases: dict[str, list[str]], insertion_order: int = 1) -> Path:
    """A tree with one pack in the folder numeric/: arrays by name (raw bytes), cases by name (the arrays it names)."""
    root = Path(support.make_temp_dir("pack_tree"))
    (root / "numeric").mkdir()
    writer = FixturePackWriter(root / "numeric")
    for name in list(arrays)[::insertion_order]:
        writer.add_array(name, arrays[name])
    for case, names in list(cases.items())[::insertion_order]:
        entries = [{"array": name, "dtype": "float64", "shape": [len(arrays[name]) // 8]} for name in names]
        writer.add_case(case, {"function": case, "inputs": {}, "inputs_after": {}, "output": entries})
    writer.finish()
    return root


def test_equal_trees_are_up_to_date() -> None:
    files = {"robot/a.json": b"{}\n", "robot/mesh.glb": b"\0"}
    assert describe_stale_fixtures(_write_tree(files), _write_tree(files)) == []


def test_missing_extra_and_changed_files_are_reported() -> None:
    committed = _write_tree({"robot/a.json": b"1", "robot/old.glb": b"\0"})
    fresh = _write_tree({"robot/a.json": b"2", "robot/new.glb": b"\0"})
    assert _headlines(describe_stale_fixtures(committed, fresh)) == [
        "missing (not committed): robot/new.glb",
        "stale (no longer recorded): robot/old.glb",
        "differs: robot/a.json",
    ]


def test_packs_that_hold_the_same_cases_and_arrays_are_up_to_date_whatever_the_layout() -> None:
    arrays = {"one": _float64_bytes(1.0, 2.0), "two": _float64_bytes(3.0)}
    cases = {"first": ["one"], "second": ["two", "one"]}
    assert describe_stale_fixtures(_write_pack_tree(arrays, cases), _write_pack_tree(arrays, cases, -1)) == []


def test_a_difference_in_a_pack_names_the_case_and_the_array() -> None:
    cases = {"first": ["one"], "second": ["two"]}
    committed = _write_pack_tree({"one": _float64_bytes(1.0), "two": _float64_bytes(2.0)}, cases)
    changed = _write_pack_tree({"one": _float64_bytes(1.0), "two": _float64_bytes(2.5)}, cases)
    assert describe_stale_fixtures(committed, changed) == ["differs: numeric/cases.json: case second: array two"]


def test_a_missing_or_extra_case_or_array_in_a_pack_is_reported() -> None:
    committed = _write_pack_tree(
        {"one": _float64_bytes(1.0), "old": _float64_bytes(1.0)}, {"first": ["one"], "gone": ["old"]}
    )
    fresh = _write_pack_tree(
        {"one": _float64_bytes(1.0), "new": _float64_bytes(1.0)}, {"first": ["one"], "added": ["new"]}
    )
    assert describe_stale_fixtures(committed, fresh) == [
        "missing (not committed): numeric/cases.json: case added",
        "stale (no longer recorded): numeric/cases.json: case gone",
        "missing (not committed): numeric/cases.json: case added: array new",
        "stale (no longer recorded): numeric/cases.json: case gone: array old",
    ]


def test_a_changed_record_in_a_pack_is_reported_with_its_case() -> None:
    committed = _write_pack_tree({"one": _float64_bytes(1.0)}, {"first": ["one"]})
    fresh = _write_pack_tree({"one": _float64_bytes(1.0)}, {"first": []})
    assert describe_stale_fixtures(committed, fresh) == ["differs: numeric/cases.json: case first"]


def _float64_bytes(*values: float) -> bytes:
    return np.array(values, dtype="<f8").tobytes()


def test_gaussian_outputs_may_differ_within_1e12_and_nothing_else_may() -> None:
    gaussian = "gaussian_filter.output.filtered.0"
    other = "pairwise_sum.output.sums"
    cases = {"gaussian_filter": [gaussian], "pairwise_sum": [other]}
    committed = _write_pack_tree({gaussian: _float64_bytes(1.0, -2.5), other: _float64_bytes(1.0)}, cases)
    within = _write_pack_tree({gaussian: _float64_bytes(1.0 + 4e-16, -2.5 - 5e-13), other: _float64_bytes(1.0)}, cases)
    assert describe_stale_fixtures(committed, within) == []
    beyond = _write_pack_tree({gaussian: _float64_bytes(1.0, -2.5 + 2e-12), other: _float64_bytes(1.0 + 4e-16)}, cases)
    assert describe_stale_fixtures(committed, beyond) == [
        f"differs: numeric/cases.json: case gaussian_filter: array {gaussian}",
        f"differs: numeric/cases.json: case pairwise_sum: array {other}",
    ]
    longer = _write_pack_tree({gaussian: _float64_bytes(1.0, -2.5, 0.0), other: _float64_bytes(1.0)}, cases)
    assert describe_stale_fixtures(committed, longer) == [
        "differs: numeric/cases.json: case gaussian_filter",
        f"differs: numeric/cases.json: case gaussian_filter: array {gaussian}",
    ]


def test_sine_and_cosine_arrays_may_differ_within_1e9() -> None:
    cases = {"trig_a": ["trig_a.output.v"], "rotation_matrices": ["rotation_matrices.sines"]}
    committed = _write_pack_tree(
        {"trig_a.output.v": _float64_bytes(1.0), "rotation_matrices.sines": _float64_bytes(0.5)}, cases
    )
    within = _write_pack_tree(
        {"trig_a.output.v": _float64_bytes(1.0 + 5e-10), "rotation_matrices.sines": _float64_bytes(0.5 - 5e-10)}, cases
    )
    assert describe_stale_fixtures(committed, within) == []
    beyond = _write_pack_tree(
        {"trig_a.output.v": _float64_bytes(1.0 + 2e-9), "rotation_matrices.sines": _float64_bytes(0.5)}, cases
    )
    assert describe_stale_fixtures(committed, beyond) == [
        "differs: numeric/cases.json: case trig_a: array trig_a.output.v"
    ]


def test_a_stale_missing_or_extra_model_file_is_reported() -> None:
    model_file = "robot/build_model.model.json"
    up_to_date = {"robot/build_model.json": b"{}\n", model_file: b"{\n}\n"}
    assert describe_stale_fixtures(_write_tree(up_to_date), _write_tree(up_to_date)) == []
    stale = _write_tree({**up_to_date, model_file: b'{\n "base_margin": 2\n}\n'})
    assert _headlines(describe_stale_fixtures(stale, _write_tree(up_to_date))) == [f"differs: {model_file}"]
    without_model_file = _write_tree({"robot/build_model.json": b"{}\n"})
    assert describe_stale_fixtures(without_model_file, _write_tree(up_to_date)) == [
        f"missing (not committed): {model_file}"
    ]
    assert describe_stale_fixtures(_write_tree(up_to_date), without_model_file) == [
        f"stale (no longer recorded): {model_file}"
    ]


def test_model_file_with_other_line_ends_is_reported() -> None:
    model_file = "robot/build_model.model.json"
    committed = _write_tree({model_file: b"{\r\n}\r\n"})
    assert _headlines(describe_stale_fixtures(committed, _write_tree({model_file: b"{\n}\n"}))) == [
        f"differs: {model_file}"
    ]


if __name__ == "__main__":
    support.run_tests(globals())
