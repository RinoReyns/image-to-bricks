"""cpp/tools/parity/colour_fixtures.py: the tables of the OpenCV colour conversions (parity_data/colour), checked
against the committed files and against OpenCV called directly (no mesh library needed), and the package's calls of
OpenCV checked to have the shape the tool records."""

import contextlib
import functools
import hashlib
import os
import sys
from collections.abc import Iterator
from pathlib import Path
from unittest import mock

import cv2
import numpy as np
import support
from numpy.typing import NDArray

support.stub_mesh_libraries()
sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.colour_fixtures import (
    COLOUR_FIXTURE_MAKERS,
    COLOUR_FOLDER_NAME,
    COLOUR_TABLES,
    EDGE_COLOUR_AXIS,
    EDGE_LIGHTNESS,
    HALF_STEP_SAMPLES,
    LAB_SAMPLES,
    SAMPLE_COUNT,
    half_step_colours,
    lab_samples,
    package_lab_to_rgb,
    package_rgb_to_lab_bytes,
    write_colour_fixtures,
)
from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.colours.palette_matching import SAT_BOOST, enhance_colors
from image_to_bricks.colours.surface_cleanup import denoise_voxel_colors

COMMITTED_PARITY_DATA = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
WHOLE_COLOUR_COUNT = 1 << 24
type CallShape = tuple[tuple[int, ...], str, int]  # (shape without the pixel count, dtype name, conversion code)


@functools.cache
def fresh_folder() -> Path:
    """The fixtures, written once for all tests of this module (the full tables take a few seconds)."""
    return write_colour_fixtures(Path(support.make_temp_dir("colour_fresh")))


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    committed = COMMITTED_PARITY_DATA / COLOUR_FOLDER_NAME
    assert describe_stale_fixtures(committed, fresh_folder()) == [], (
        "cpp/tests/parity_data/colour is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_every_conversion_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    for conversion_file in COLOUR_FIXTURE_MAKERS:
        record = read_stage_record(fresh_folder(), conversion_file)
        assert list(record) == ["function", "inputs", "inputs_after", "output"]
        assert record["inputs_after"] == {}
    assert b"\r" not in (fresh_folder() / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in fresh_folder().iterdir())


def whole_colours() -> NDArray[np.uint8]:
    """Every 8-bit colour as RGB rows, red slowest."""
    numbers = np.arange(WHOLE_COLOUR_COUNT, dtype=np.uint32)
    return np.stack([(numbers >> 16) & 0xFF, (numbers >> 8) & 0xFF, numbers & 0xFF], axis=1).astype(np.uint8)


def test_the_whole_colour_hash_is_opencvs_lab_of_one_pixel_per_row() -> None:
    """Independent of rgb_to_lab: cv2 itself on every colour as an image one pixel wide, red slowest."""
    record = read_stage_record(fresh_folder(), "rgb_to_lab")
    assert record["inputs"]["tables"][0] == {"channel_value_count": 256, "channel_value_step": 1.0}
    rgb = whole_colours().astype(np.float32)
    lab = cv2.cvtColor((rgb / np.float32(255)).reshape(-1, 1, 3), cv2.COLOR_RGB2LAB)
    assert record["output"]["table_sha256"][0] == hashlib.sha256(lab.astype("<f4").tobytes()).hexdigest()


def test_the_half_step_hash_is_opencvs_lab_of_a_million_medians() -> None:
    """Independent of rgb_to_lab: cv2 itself on the drawn colours, which are all half steps of 0 .. 255."""
    record = read_stage_record(fresh_folder(), "rgb_to_lab")
    assert record["inputs"]["half_step_samples"] == HALF_STEP_SAMPLES._asdict()
    colours = half_step_colours(HALF_STEP_SAMPLES)
    assert colours.shape == (1_000_000, 3)
    assert set(np.unique(colours * 2).tolist()) == set(range(511))
    lab = cv2.cvtColor((colours.astype(np.float32) / np.float32(255)).reshape(-1, 1, 3), cv2.COLOR_RGB2LAB)
    assert record["output"]["half_step_sha256"] == hashlib.sha256(lab.astype("<f4").tobytes()).hexdigest()


def test_the_table_and_every_sample_are_recorded() -> None:
    record = read_stage_record(fresh_folder(), "rgb_to_lab")
    assert len(record["output"]["table_sha256"]) == len(COLOUR_TABLES) == len(record["inputs"]["tables"])
    samples = read_fixture_array(fresh_folder(), record["inputs"]["sample_rgb"])
    lab = read_fixture_array(fresh_folder(), record["output"]["sample_lab"])
    assert samples.shape == lab.shape == (SAMPLE_COUNT, 3)
    assert samples.dtype == lab.dtype == np.float32
    assert samples.min() >= 0 and samples.max() <= 255


def test_the_lab_to_rgb_table_hash_is_opencvs_rgb_of_the_boosted_lab_of_every_whole_colour() -> None:
    """Independent of the tool's helpers: cv2 itself, one pixel per row, a and b times float32(1.3)."""
    record = read_stage_record(fresh_folder(), "lab_to_rgb")
    assert record["inputs"]["tables"][0] == {"channel_value_count": 256, "channel_value_step": 1.0}
    assert record["inputs"]["colour_axis_factor"] == SAT_BOOST
    rgb = whole_colours().astype(np.float32) / np.float32(255)
    lab = np.asarray(cv2.cvtColor(rgb.reshape(-1, 1, 3), cv2.COLOR_RGB2LAB), dtype=np.float32)
    lab[..., 1:] *= np.float32(SAT_BOOST)
    back = cv2.cvtColor(lab, cv2.COLOR_LAB2RGB)
    assert record["output"]["table_sha256"][0] == hashlib.sha256(back.astype("<f4").tobytes()).hexdigest()


def test_the_lab_samples_reach_outside_the_gamut_and_their_hash_is_opencvs() -> None:
    record = read_stage_record(fresh_folder(), "lab_to_rgb")
    assert record["inputs"]["lab_samples"] == {
        name: list(value) if isinstance(value, tuple) else value for name, value in LAB_SAMPLES._asdict().items()
    }
    lab = lab_samples(LAB_SAMPLES)
    assert lab.shape == (1_000_000, 3)
    assert lab[:, 0].min() < 0 and lab[:, 0].max() > 100
    rgb = cv2.cvtColor(lab.reshape(-1, 1, 3), cv2.COLOR_LAB2RGB)
    assert record["output"]["lab_samples_sha256"] == hashlib.sha256(rgb.astype("<f4").tobytes()).hexdigest()


def test_the_edge_grid_has_every_combination_and_opencvs_rgb() -> None:
    record = read_stage_record(fresh_folder(), "lab_to_rgb")
    lab = read_fixture_array(fresh_folder(), record["inputs"]["edge_lab"])
    rgb = read_fixture_array(fresh_folder(), record["output"]["edge_rgb"])
    assert lab.shape == rgb.shape == (len(EDGE_LIGHTNESS) * len(EDGE_COLOUR_AXIS) ** 2, 3)
    assert np.float32(8.0) in lab[:, 0]
    assert np.array_equal(rgb, cv2.cvtColor(lab.reshape(-1, 1, 3), cv2.COLOR_LAB2RGB).reshape(-1, 3))


def test_the_byte_table_hash_is_opencvs_uint8_lab_of_every_colour() -> None:
    record = read_stage_record(fresh_folder(), "rgb_to_lab_bytes")
    assert record["inputs"]["tables"][0] == {"channel_value_count": 256, "channel_value_step": 1.0}
    lab = cv2.cvtColor(whole_colours().reshape(-1, 1, 3), cv2.COLOR_RGB2LAB)
    assert record["output"]["table_sha256"][0] == hashlib.sha256(lab.tobytes()).hexdigest()


@contextlib.contextmanager
def recorded_cvt_color_calls() -> Iterator[list[CallShape]]:
    """Every cv2.cvtColor call while the block runs, as (shape without the pixel count, dtype, code), filled in when the
    block ends."""
    calls: list[CallShape] = []
    with mock.patch.object(cv2, "cvtColor", wraps=cv2.cvtColor) as recorder:
        yield calls
    calls.extend(
        (tuple(call.args[0].shape[1:]), call.args[0].dtype.name, call.args[1]) for call in recorder.call_args_list
    )


def test_enhance_colors_converts_back_as_the_fixture_tool_does() -> None:
    colours = np.arange(2 * 3 * 4 * 3, dtype=np.uint8).reshape(2, 3, 4, 3)
    surface = np.ones((2, 3, 4), dtype=bool)
    with recorded_cvt_color_calls() as package_calls:
        enhance_colors(colours, surface)
    with recorded_cvt_color_calls() as tool_calls:
        package_lab_to_rgb(np.zeros((5, 3), dtype=np.float32))
    assert package_calls[-1] == tool_calls[0] == ((1, 3), "float32", cv2.COLOR_LAB2RGB)


def test_denoise_voxel_colors_converts_as_the_fixture_tool_does() -> None:
    colours = np.arange(2 * 3 * 4 * 3, dtype=np.uint8).reshape(2, 3, 4, 3)
    grid = np.ones((2, 3, 4), dtype=bool)
    with recorded_cvt_color_calls() as package_calls:
        denoise_voxel_colors(colours, grid, iters=1)
    with recorded_cvt_color_calls() as tool_calls:
        package_rgb_to_lab_bytes(np.zeros((5, 3), dtype=np.uint8))
    assert package_calls == tool_calls == [((1, 3), "uint8", cv2.COLOR_RGB2LAB)]


if __name__ == "__main__":
    support.run_tests(globals())
