"""cpp/tools/parity: how stage values are written as fixtures, what the recording wrappers record and how stale
fixtures are found, on synthetic data (no mesh library needed)."""

import json
import os
import sys
import types
from dataclasses import dataclass
from pathlib import Path
from typing import Any, NamedTuple

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.stage_encoding import MAX_FIXTURE_FILE_BYTES, FixtureEncoder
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
    return FixtureEncoder(Path(support.make_temp_dir("fixtures")), placeholder_by_folder or {})


def _read_array(encoder: FixtureEncoder, entry: dict[str, Any]) -> NDArray[np.generic]:
    content = (encoder.case_dir / entry["array"]).read_bytes()
    return np.frombuffer(content, np.dtype(entry["dtype"]).newbyteorder("<")).reshape(entry["shape"])


def test_array_is_written_raw_with_shape_and_dtype() -> None:
    encoder = _new_encoder()
    grid = np.arange(24, dtype=np.int32).reshape(2, 3, 4).transpose(2, 0, 1)
    entry: Any = encoder.encode(grid, "stage.out")
    assert entry == {"array": "stage.out.bin", "dtype": "int32", "shape": [4, 2, 3]}
    assert np.array_equal(_read_array(encoder, entry), grid)


def test_big_endian_array_is_written_little_endian() -> None:
    encoder = _new_encoder()
    entry: Any = encoder.encode(np.array([1, 2], dtype=">i4"), "stage.out")
    assert (encoder.case_dir / entry["array"]).read_bytes() == b"\x01\0\0\0\x02\0\0\0"


def test_equal_arrays_share_one_file() -> None:
    encoder = _new_encoder()
    first: Any = encoder.encode(np.ones(3), "first.out")
    second: Any = encoder.encode(np.ones(3), "second.in.grid")
    other_dtype: Any = encoder.encode(np.ones(3, np.float32), "third.out")
    assert second["array"] == first["array"]
    assert other_dtype["array"] == "third.out.bin"
    assert sorted(path.name for path in encoder.case_dir.iterdir()) == ["first.out.bin", "third.out.bin"]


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
        assert "stage.out.bin" in str(error)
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
    record = json.loads((encoder.case_dir / "_fill_first_cell.json").read_text(encoding="utf-8"))
    assert record["inputs"]["value"] == 7
    assert list(record["inputs_after"]) == ["grid"]
    assert _read_array(encoder, record["inputs"]["grid"]).tolist() == [0, 0]
    assert _read_array(encoder, record["inputs_after"]["grid"]).tolist() == [7, 0]
    assert record["output"] == 7
    assert (encoder.case_dir / "_fill_first_cell_2.json").exists()


def _write_tree(files: dict[str, bytes]) -> Path:
    root = Path(support.make_temp_dir("tree"))
    for name, content in files.items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_bytes(content)
    return root


def test_equal_trees_are_up_to_date() -> None:
    files = {"robot/a.json": b"{}\n", "robot/a.out.bin": b"\0"}
    assert describe_stale_fixtures(_write_tree(files), _write_tree(files)) == []


def test_missing_extra_and_changed_files_are_reported() -> None:
    committed = _write_tree({"robot/a.json": b"1", "robot/old.bin": b"\0"})
    fresh = _write_tree({"robot/a.json": b"2", "robot/new.bin": b"\0"})
    assert describe_stale_fixtures(committed, fresh) == [
        "missing (not committed): robot/new.bin",
        "stale (no longer recorded): robot/old.bin",
        "differs: robot/a.json",
    ]


def _float64_bytes(*values: float) -> bytes:
    return np.array(values, dtype="<f8").tobytes()


def test_gaussian_outputs_may_differ_within_1e12_and_nothing_else_may() -> None:
    gaussian = "numeric/gaussian_filter.output.filtered.0.bin"
    other = "numeric/pairwise_sum.output.sums.bin"
    committed = _write_tree({gaussian: _float64_bytes(1.0, -2.5), other: _float64_bytes(1.0)})
    within = _write_tree({gaussian: _float64_bytes(1.0 + 4e-16, -2.5 - 5e-13), other: _float64_bytes(1.0)})
    assert describe_stale_fixtures(committed, within) == []
    beyond = _write_tree({gaussian: _float64_bytes(1.0, -2.5 + 2e-12), other: _float64_bytes(1.0 + 4e-16)})
    assert describe_stale_fixtures(committed, beyond) == [f"differs: {gaussian}", f"differs: {other}"]
    longer = _write_tree({gaussian: _float64_bytes(1.0, -2.5, 0.0), other: _float64_bytes(1.0)})
    assert describe_stale_fixtures(committed, longer) == [f"differs: {gaussian}"]
    numeric_only = _write_tree({"gaussian_filter.output.filtered.0.bin": _float64_bytes(1.0)})
    numeric_only_within = _write_tree({"gaussian_filter.output.filtered.0.bin": _float64_bytes(1.0 + 4e-16)})
    assert describe_stale_fixtures(numeric_only, numeric_only_within) == []


def test_a_stale_missing_or_extra_model_file_is_reported() -> None:
    model_file = "robot/build_model.model.json"
    up_to_date = {"robot/build_model.json": b"{}\n", model_file: b"{\n}\n"}
    assert describe_stale_fixtures(_write_tree(up_to_date), _write_tree(up_to_date)) == []
    stale = _write_tree({**up_to_date, model_file: b'{\n "base_margin": 2\n}\n'})
    assert describe_stale_fixtures(stale, _write_tree(up_to_date)) == [f"differs: {model_file}"]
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
    assert describe_stale_fixtures(committed, _write_tree({model_file: b"{\n}\n"})) == [f"differs: {model_file}"]


if __name__ == "__main__":
    support.run_tests(globals())
