"""cpp/tools/parity/colour_fixtures.py: the tables of the OpenCV colour conversions (parity_data/colour), checked
against the committed files and against OpenCV called directly (no mesh library needed)."""

import functools
import hashlib
import os
import sys
from pathlib import Path

import cv2
import numpy as np
import support

support.stub_mesh_libraries()
sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.colour_fixtures import (
    COLOUR_FIXTURE_MAKERS,
    COLOUR_FOLDER_NAME,
    COLOUR_TABLES,
    HALF_STEP_SAMPLES,
    SAMPLE_COUNT,
    half_step_colours,
    write_colour_fixtures,
)
from parity.fixture_compare import describe_stale_fixtures
from parity.stage_encoding import MAX_FIXTURE_FILE_BYTES, read_fixture_array, read_stage_record

COMMITTED_PARITY_DATA = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
WHOLE_COLOUR_COUNT = 1 << 24


@functools.cache
def fresh_folder() -> Path:
    """The fixtures, written once for all tests of this module (the full tables take a few seconds)."""
    return write_colour_fixtures(Path(support.make_temp_dir("colour_fresh")))


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    committed = COMMITTED_PARITY_DATA / COLOUR_FOLDER_NAME
    assert describe_stale_fixtures(committed, fresh_folder()) == [], (
        "cpp/tests/parity_data/colour is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_every_conversion_has_a_stage_file_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    for conversion_file in COLOUR_FIXTURE_MAKERS:
        record = read_stage_record(fresh_folder(), conversion_file)
        assert list(record) == ["function", "inputs", "inputs_after", "output"]
        assert record["inputs_after"] == {}
        assert b"\r" not in (fresh_folder() / f"{conversion_file}.json").read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in fresh_folder().iterdir())


def test_the_whole_colour_hash_is_opencvs_lab_of_one_pixel_per_row() -> None:
    """Independent of rgb_to_lab: cv2 itself on every colour as an image one pixel wide, red slowest."""
    record = read_stage_record(fresh_folder(), "rgb_to_lab")
    assert record["inputs"]["tables"][0] == {"channel_value_count": 256, "channel_value_step": 1.0}
    numbers = np.arange(WHOLE_COLOUR_COUNT, dtype=np.uint32)
    rgb = np.stack([(numbers >> 16) & 0xFF, (numbers >> 8) & 0xFF, numbers & 0xFF], axis=1).astype(np.float32)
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
