"""Parity fixtures of the C++ OpenCV colour conversions (`itb::numeric`, src/numeric/colour): what the package's own
`palette_matching.rgb_to_lab` (OpenCV's `cvtColor(..., COLOR_RGB2LAB)` of float32 values / 255, one pixel per row)
gives for every input it can get.

Full tables are stored as the sha256 of their output (L, a, b as little-endian float32, red slowest, blue fastest), so
the C++ test checks every colour without 200 MB of fixture data (docs/cpp_port/PLAN.md 4.2.1):
- whole colours 0 .. 255 per channel (surface colours, palette colours, single cells): 2^24 colours;
- half steps 0, 0.5, .. 255 (the medians of `cluster_to_lego`, `np.median` of uint8 values): 511^3 colours.
Seeded samples of region means (`map_regions_to_lego`: float32 sum / count) are stored with their Lab values.

The file `cpp/tests/parity_data/colour/rgb_to_lab.json` has the stage-file form of stage_encoding.py;
make_stage_fixtures.py writes it, so `--check` finds a stale one. OpenCV builds its Lab tables with its own software
floating point and runs integer / IEEE float operations per pixel, so the file is the same on every x86-64 platform.
"""

import hashlib
from collections.abc import Iterator
from pathlib import Path
from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.numeric_fixtures import FixtureContent, FixtureMaker, write_seeded_fixture_files

from image_to_bricks.colours.palette_matching import rgb_to_lab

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


COLOUR_TABLES = (_ColourTable(256, 1.0), _ColourTable(511, 0.5))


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


def _region_mean_samples(inputs_random: np.random.RandomState) -> NDArray[np.float32]:
    """Mean RGB of random regions as map_regions_to_lego computes it: float32 sum of the cells / cell count."""
    means = np.empty((SAMPLE_COUNT, CHANNELS), np.float32)
    for sample in range(SAMPLE_COUNT):
        cell_count = int(inputs_random.randint(1, LARGEST_REGION_CELLS + 1, dtype=np.int64))
        cells = inputs_random.randint(0, CHANNEL_MAXIMUM + 1, (cell_count, CHANNELS), dtype=np.int64).astype(np.float32)
        means[sample] = cells.sum(axis=0, dtype=np.float32) / cell_count
    return means


def _rgb_to_lab(inputs_random: np.random.RandomState) -> FixtureContent:
    """rgb_to_lab of the full tables (as sha256) and of region-mean samples."""
    samples = _region_mean_samples(inputs_random)
    inputs = {"tables": list(COLOUR_TABLES), "sample_rgb": samples}
    output = {
        "table_sha256": [lab_table_sha256(table) for table in COLOUR_TABLES],
        "sample_lab": rgb_to_lab(samples),
    }
    return inputs, output


# file name -> (the Python function the outputs come from, the maker of inputs and output)
COLOUR_FIXTURE_MAKERS: dict[str, tuple[str, FixtureMaker]] = {
    "rgb_to_lab": ("image_to_bricks.colours.palette_matching.rgb_to_lab", _rgb_to_lab),
}


def write_colour_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/colour/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / COLOUR_FOLDER_NAME
    folder.mkdir(parents=True)
    write_seeded_fixture_files(folder, COLOUR_FIXTURE_MAKERS, INPUT_SEED)
    return folder
