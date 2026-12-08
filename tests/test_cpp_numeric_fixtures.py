"""cpp/tools/parity/numeric_fixtures.py: the seeded arrays of the numpy replicas (parity_data/numeric), checked against
the committed files and against numpy itself (no mesh library needed)."""

import json
import os
import sys
from pathlib import Path
from typing import Any

import numpy as np
import support
from numpy.typing import NDArray
from scipy import ndimage

support.stub_mesh_libraries()
sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.numeric_fixtures import (
    FIXTURE_MAKERS,
    GAUSSIAN_MODES,
    NUMERIC_FOLDER_NAME,
    label_structure,
    write_numeric_fixtures,
)
from parity.stage_encoding import MAX_FIXTURE_FILE_BYTES

COMMITTED_PARITY_DATA = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"


def _write_fresh(prefix: str) -> Path:
    return write_numeric_fixtures(Path(support.make_temp_dir(prefix)))


def _read_record(folder: Path, function_file: str) -> dict[str, Any]:
    record: dict[str, Any] = json.loads((folder / f"{function_file}.json").read_text(encoding="utf-8"))
    return record


def _read_array(folder: Path, entry: dict[str, Any]) -> NDArray[Any]:
    raw = np.fromfile(folder / entry["array"], dtype=np.dtype(entry["dtype"]).newbyteorder("<"))
    return raw.reshape(entry["shape"])


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    fresh = _write_fresh("numeric_fresh")
    committed = COMMITTED_PARITY_DATA / NUMERIC_FOLDER_NAME
    assert describe_stale_fixtures(committed, fresh) == [], (
        "cpp/tests/parity_data/numeric is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    assert describe_stale_fixtures(_write_fresh("numeric_first"), _write_fresh("numeric_second")) == []


def test_every_function_has_a_stage_file_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _write_fresh("numeric_files")
    for function_file in FIXTURE_MAKERS:
        record = _read_record(folder, function_file)
        assert list(record) == ["function", "inputs", "inputs_after", "output"]
        assert record["inputs_after"] == {}
        assert b"\r" not in (folder / f"{function_file}.json").read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_the_recorded_sums_are_numpys_sums_of_the_recorded_arrays() -> None:
    folder = _write_fresh("numeric_sums")
    record = _read_record(folder, "pairwise_sum")
    sums = _read_array(folder, record["output"]["sums"])
    arrays = [_read_array(folder, entry) for entry in record["inputs"]["arrays"]]
    assert [array.size for array in arrays][:3] == [0, 1, 2]
    assert sums.tobytes() == np.array([np.sum(array) for array in arrays]).tobytes()


def test_the_recorded_regions_are_scipys_labels_of_the_recorded_masks() -> None:
    folder = _write_fresh("numeric_label")
    record = _read_record(folder, "label")
    calls, results = record["inputs"]["calls"], record["output"]["regions"]
    assert len(calls) == len(results) > 0
    assert {call["structure"] for call in calls} == {"default", "cross", "ones", "face"}
    assert {len(call["mask"]["shape"]) for call in calls} == {2, 3}
    for call, result in zip(calls, results, strict=True):
        mask = _read_array(folder, call["mask"])
        structure = None if call["structure"] == "default" else label_structure(call["structure"], mask.ndim)
        labels, region_count = ndimage.label(mask, structure=structure)
        assert result["region_count"] == region_count
        assert _read_array(folder, result["labels"]).tobytes() == labels.astype(np.int32).tobytes()


MIN_TIED_CELL_SHARE = 0.25  # the EDT masks exist for their ties: at least this share of mask cells has 2+ nearest


def _count_tied_cells(mask: NDArray[np.bool_]) -> int:
    """Cells of the mask with two or more equally near cells outside it (brute force over integer squared distances)."""
    outside, inside = np.argwhere(~mask), np.argwhere(mask)
    squared_distances = ((inside[:, None, :] - outside[None, :, :]) ** 2).sum(axis=-1)
    nearest_counts = (squared_distances == squared_distances.min(axis=1, keepdims=True)).sum(axis=1)
    return int((nearest_counts > 1).sum())


def test_the_recorded_nearest_cells_are_scipys_edt_indices_of_the_recorded_masks() -> None:
    folder = _write_fresh("numeric_edt")
    record = _read_record(folder, "distance_transform_edt")
    masks = [_read_array(folder, entry) for entry in record["inputs"]["masks"]]
    indices = [_read_array(folder, entry) for entry in record["output"]["indices"]]
    assert len(masks) == len(indices) > 0
    assert {mask.ndim for mask in masks} == {3}
    assert all(not mask.all() for mask in masks)
    for mask, recorded in zip(masks, indices, strict=True):
        _, expected = ndimage.distance_transform_edt(mask, return_indices=True)
        assert recorded.tobytes() == expected.astype(np.int32).tobytes()
    mask_cell_count = sum(int(mask.sum()) for mask in masks)
    assert sum(_count_tied_cells(mask) for mask in masks) >= MIN_TIED_CELL_SHARE * mask_cell_count


GAUSSIAN_TRUNCATE_FOR_LONG_KERNELS = 4.0
GAUSSIAN_FIXTURE_TOLERANCE = 1e-12  # numpy's exp differs between platforms (DEVIATIONS.md D1)


def test_the_recorded_gaussian_filters_are_scipys_and_cover_every_mode_and_long_kernels() -> None:
    folder = _write_fresh("numeric_gaussian")
    record = _read_record(folder, "gaussian_filter")
    calls, results = record["inputs"]["calls"], record["output"]["filtered"]
    assert len(calls) == len(results) > 0
    assert {call["mode"] for call in calls} == set(GAUSSIAN_MODES)
    values = [_read_array(folder, call["values"]) for call in calls]
    assert {array.ndim for array in values} == {2, 3}
    assert all(np.abs(array).max() < 64 for array in values)
    assert any(
        int(GAUSSIAN_TRUNCATE_FOR_LONG_KERNELS * max(call["sigmas"]) + 0.5) > max(array.shape)
        for call, array in zip(calls, values, strict=True)
        if call["radius"] is None and call["truncate"] == GAUSSIAN_TRUNCATE_FOR_LONG_KERNELS
    )
    for call, array, result in zip(calls, values, results, strict=True):
        expected = ndimage.gaussian_filter(
            array,
            call["sigmas"],
            mode=call["mode"],
            cval=call["cval"],
            truncate=call["truncate"],
            radius=call["radius"],
        )
        assert np.abs(_read_array(folder, result) - expected).max(initial=0.0) <= GAUSSIAN_FIXTURE_TOLERANCE


if __name__ == "__main__":
    support.run_tests(globals())
