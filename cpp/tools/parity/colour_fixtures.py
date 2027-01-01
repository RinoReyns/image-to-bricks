"""Parity fixtures of the C++ OpenCV colour conversions (`itb::numeric`, src/numeric/colour): what the package's three
OpenCV calls give for every input they can get, always with the package's call shape (one pixel per row, which decides
OpenCV's loop: docs/cpp_port/PLAN.md 4.3):
- `rgb_to_lab`: the package's own `palette_matching.rgb_to_lab` (float32 values / 255, `COLOR_RGB2LAB`);
- `lab_to_rgb`: `cvtColor(..., COLOR_LAB2RGB)` of float32 as `palette_matching.enhance_colors` calls it;
- `rgb_to_lab_bytes`: `cvtColor(..., COLOR_RGB2LAB)` of uint8 as `surface_cleanup.denoise_voxel_colors` calls it.
tests/test_cpp_colour_fixtures.py checks that the two package functions still call OpenCV that way.

Outputs are stored as the sha256 of L, a, b (little-endian float32), so the C++ test checks millions of colours
without megabytes of fixture data (docs/cpp_port/PLAN.md 4.2.1):
- the full table of whole colours 0 .. 255 per channel (surface colours, palette colours, single cells): 2^24 colours,
  red slowest, blue fastest;
- 1 000 000 half-step colours 0, 0.5, .. 255 (the medians of `cluster_to_lego`, `np.median` of uint8 values), drawn
  with numpy's `RandomState(seed).uniform(0, 511, 3 * count)`, floored and halved (red, green, blue of each colour in
  turn), which the C++ test draws with `LegacyRandomState`. The full half-step table (511^3) took 10 min in an MSVC
  Debug build (user's choice 2026-12-12: samples).
Seeded samples of region means (`map_regions_to_lego`: float32 sum / count) are stored with their Lab values.
Lab -> RGB: the sha256 of the Lab of every whole colour with a and b times SAT_BOOST (float32, as enhance_colors; L is
left as it is: enhance_colors' float32 `** 0.85` uses the platform's powf, P4.2), the sha256 of 1 000 000 Lab colours
drawn with `RandomState` (L -20 .. 120, a and b -200 .. 200: outside the gamut and outside 0 .. 100), and a grid of
edge values (L around 0, 8 and 100; a and b up to +-500) stored with their RGB values. 8-bit RGB -> Lab: the sha256 of
all 2^24 colours (L, a, b bytes).

The file `cpp/tests/parity_data/colour/rgb_to_lab.json` has the stage-file form of stage_encoding.py;
make_stage_fixtures.py writes it, so `--check` finds a stale one. OpenCV builds its Lab tables with its own software
floating point and runs integer / IEEE float operations per pixel, so the files are the same on every x86-64 platform.
"""

import hashlib
from collections.abc import Iterator
from pathlib import Path
from typing import NamedTuple

import cv2
import numpy as np
from numpy.typing import NDArray
from parity.numeric_fixtures import FixtureContent, FixtureMaker, write_seeded_fixture_files

from image_to_bricks.colours.palette_matching import SAT_BOOST, rgb_to_lab

COLOUR_FOLDER_NAME = "colour"
INPUT_SEED = 20261212  # the stream that draws the samples
CHANNEL_MAXIMUM = 255  # the package's RGB values run 0 .. 255
SAMPLE_COUNT = 4096
LARGEST_REGION_CELLS = 500  # region sizes of the samples: 1 .. 500 cells
CHANNELS = 3
LAB_TABLE_BYTE_ORDER = "<f4"  # what the hashes cover: L, a, b of each colour as little-endian float32


class _ColourTable(NamedTuple):
    channel_value_count: int  # values per channel: 0, step, 2 * step, .. 255
    channel_value_step: float


class _HalfStepSamples(NamedTuple):
    seed: int  # numpy RandomState seed of the draws
    sample_count: int
    channel_value_count: int  # draws are floored values of uniform(0, channel_value_count)
    channel_value_step: float  # ... times this step


class _LabSamples(NamedTuple):
    seed: int  # numpy RandomState seed of the draws: all L, then all a, then all b
    sample_count: int
    lightness_range: tuple[float, float]  # uniform(low, high) of L
    colour_axis_range: tuple[float, float]  # ... of a and of b


COLOUR_TABLES = (_ColourTable(256, 1.0),)
LAB_SAMPLES = _LabSamples(
    seed=20261214, sample_count=1_000_000, lightness_range=(-20.0, 120.0), colour_axis_range=(-200.0, 200.0)
)
EDGE_LIGHTNESS = (-1.0, 0.0, 1e-6, 7.9999995, 8.0, 8.000001, 50.0, 99.99999, 100.0, 100.00001)  # L <= 8 is linear
EDGE_COLOUR_AXIS = (-500.0, -128.0, 0.0, 60.0, 127.0, 500.0)
HALF_STEP_SAMPLES = _HalfStepSamples(
    seed=20261213, sample_count=1_000_000, channel_value_count=511, channel_value_step=0.5
)


def _channel_values(table: _ColourTable) -> NDArray[np.float64]:
    return np.arange(table.channel_value_count, dtype=np.float64) * table.channel_value_step


def _table_slices(table: _ColourTable) -> Iterator[NDArray[np.float64]]:
    """The colours of a table, one red value at a time: (green, blue) pairs with blue fastest, as RGB rows."""
    values = _channel_values(table)
    green, blue = np.meshgrid(values, values, indexing="ij")
    for red in values:
        yield np.stack([np.full(green.size, red), green.ravel(), blue.ravel()], axis=1)


def lab_table_sha256(table: _ColourTable) -> str:
    """sha256 of rgb_to_lab of every colour of the table, in table order."""
    hasher = hashlib.sha256()
    for rgb in _table_slices(table):
        hasher.update(rgb_to_lab(rgb).astype(LAB_TABLE_BYTE_ORDER).tobytes())
    return hasher.hexdigest()


def half_step_colours(samples: _HalfStepSamples) -> NDArray[np.float64]:
    """The drawn half-step colours as RGB rows of 0 .. 255."""
    draws = np.random.RandomState(samples.seed).uniform(0, samples.channel_value_count, CHANNELS * samples.sample_count)
    rows: NDArray[np.float64] = np.floor(draws) * samples.channel_value_step
    return rows.reshape(samples.sample_count, CHANNELS)


def half_step_sha256(samples: _HalfStepSamples) -> str:
    """sha256 of rgb_to_lab of the drawn half-step colours, in draw order."""
    lab = rgb_to_lab(half_step_colours(samples))
    return hashlib.sha256(lab.astype(LAB_TABLE_BYTE_ORDER).tobytes()).hexdigest()


def _region_mean_samples(inputs_random: np.random.RandomState) -> NDArray[np.float32]:
    """Mean RGB of random regions as map_regions_to_lego computes it: float32 sum of the cells / cell count."""
    means = np.empty((SAMPLE_COUNT, CHANNELS), np.float32)
    for sample in range(SAMPLE_COUNT):
        cell_count = int(inputs_random.randint(1, LARGEST_REGION_CELLS + 1, dtype=np.int64))
        cells = inputs_random.randint(0, CHANNEL_MAXIMUM + 1, (cell_count, CHANNELS), dtype=np.int64).astype(np.float32)
        means[sample] = cells.sum(axis=0, dtype=np.float32) / cell_count
    return means


def _rgb_to_lab(inputs_random: np.random.RandomState) -> FixtureContent:
    """rgb_to_lab of the full table and the half-step samples (as sha256), and of region-mean samples."""
    samples = _region_mean_samples(inputs_random)
    inputs: dict[str, object] = {
        "tables": list(COLOUR_TABLES),
        "half_step_samples": HALF_STEP_SAMPLES,
        "sample_rgb": samples,
    }
    output: dict[str, object] = {
        "table_sha256": [lab_table_sha256(table) for table in COLOUR_TABLES],
        "half_step_sha256": half_step_sha256(HALF_STEP_SAMPLES),
        "sample_lab": rgb_to_lab(samples),
    }
    return inputs, output


def package_lab_to_rgb(lab: NDArray[np.float32]) -> NDArray[np.float32]:
    """OpenCV's Lab -> RGB as enhance_colors calls it: float32, one pixel per row."""
    rgb = cv2.cvtColor(lab.reshape(-1, 1, 3).astype(np.float32), cv2.COLOR_LAB2RGB)
    return np.asarray(rgb.reshape(-1, CHANNELS), dtype=np.float32)


def package_rgb_to_lab_bytes(rgb: NDArray[np.uint8]) -> NDArray[np.uint8]:
    """OpenCV's 8-bit RGB -> Lab as denoise_voxel_colors calls it: uint8, one pixel per row."""
    return np.asarray(cv2.cvtColor(rgb.reshape(-1, 1, 3), cv2.COLOR_RGB2LAB).reshape(-1, CHANNELS), dtype=np.uint8)


def boosted_lab(rgb: NDArray[np.float64]) -> NDArray[np.float32]:
    """rgb_to_lab with a and b times SAT_BOOST, as enhance_colors multiplies them (float32 times float32(1.3))."""
    lab = rgb_to_lab(rgb)
    lab[:, 1:] *= SAT_BOOST
    return lab


def boosted_lab_to_rgb_table_sha256(table: _ColourTable) -> str:
    """sha256 of R, G, B (little-endian float32) of the boosted Lab of every colour of the table, in table order."""
    hasher = hashlib.sha256()
    for rgb in _table_slices(table):
        hasher.update(package_lab_to_rgb(boosted_lab(rgb)).astype(LAB_TABLE_BYTE_ORDER).tobytes())
    return hasher.hexdigest()


def lab_samples(samples: _LabSamples) -> NDArray[np.float32]:
    """The drawn Lab colours as float32 rows."""
    random = np.random.RandomState(samples.seed)
    lightness = random.uniform(*samples.lightness_range, samples.sample_count)
    green_red = random.uniform(*samples.colour_axis_range, samples.sample_count)
    blue_yellow = random.uniform(*samples.colour_axis_range, samples.sample_count)
    return np.stack([lightness, green_red, blue_yellow], axis=1).astype(np.float32)


def edge_lab() -> NDArray[np.float32]:
    """Every combination of the edge values of L, a and b (L slowest)."""
    grid = np.meshgrid(EDGE_LIGHTNESS, EDGE_COLOUR_AXIS, EDGE_COLOUR_AXIS, indexing="ij")
    return np.stack([axis.ravel() for axis in grid], axis=1).astype(np.float32)


def byte_lab_table_sha256(table: _ColourTable) -> str:
    """sha256 of the 8-bit L, a, b of every colour of the table, in table order."""
    hasher = hashlib.sha256()
    for rgb in _table_slices(table):
        hasher.update(package_rgb_to_lab_bytes(rgb.astype(np.uint8)).tobytes())
    return hasher.hexdigest()


def _lab_to_rgb(_inputs_random: np.random.RandomState) -> FixtureContent:
    """Lab -> RGB of the boosted whole-colour table and the drawn samples (as sha256), and of the edge grid."""
    edges = edge_lab()
    inputs: dict[str, object] = {
        "tables": list(COLOUR_TABLES),
        "colour_axis_factor": SAT_BOOST,
        "lab_samples": LAB_SAMPLES,
        "edge_lab": edges,
    }
    output: dict[str, object] = {
        "table_sha256": [boosted_lab_to_rgb_table_sha256(table) for table in COLOUR_TABLES],
        "lab_samples_sha256": hashlib.sha256(
            package_lab_to_rgb(lab_samples(LAB_SAMPLES)).astype(LAB_TABLE_BYTE_ORDER).tobytes()
        ).hexdigest(),
        "edge_rgb": package_lab_to_rgb(edges),
    }
    return inputs, output


def _rgb_to_lab_bytes(_inputs_random: np.random.RandomState) -> FixtureContent:
    """8-bit RGB -> Lab of every whole colour, as sha256."""
    inputs: dict[str, object] = {"tables": list(COLOUR_TABLES)}
    output: dict[str, object] = {"table_sha256": [byte_lab_table_sha256(table) for table in COLOUR_TABLES]}
    return inputs, output


# file name -> (the Python function the outputs come from, the maker of inputs and output)
COLOUR_FIXTURE_MAKERS: dict[str, tuple[str, FixtureMaker]] = {
    "rgb_to_lab": ("image_to_bricks.colours.palette_matching.rgb_to_lab", _rgb_to_lab),
    "lab_to_rgb": (
        "cv2.cvtColor COLOR_LAB2RGB in image_to_bricks.colours.palette_matching.enhance_colors",
        _lab_to_rgb,
    ),
    "rgb_to_lab_bytes": (
        "cv2.cvtColor COLOR_RGB2LAB in image_to_bricks.colours.surface_cleanup.denoise_voxel_colors",
        _rgb_to_lab_bytes,
    ),
}


def write_colour_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/colour/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / COLOUR_FOLDER_NAME
    folder.mkdir(parents=True)
    write_seeded_fixture_files(folder, COLOUR_FIXTURE_MAKERS, INPUT_SEED)
    return folder
