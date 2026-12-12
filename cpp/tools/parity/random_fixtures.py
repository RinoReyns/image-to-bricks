"""Parity fixtures of the C++ random replicas (`itb::numeric`, src/numeric/random): the first 10 000 draws of numpy's
legacy `RandomState` and of CPython's `random.Random`, called the way the Python package calls them
(`RandomState(seed).uniform(0, 2 * np.pi, 4)` per base zone in base/stand.py; `random.Random(7).choices(sizes,
weights=[area ** 1.5])[0]` in packing/joint_retile.py), and Python's `area ** 1.5` for every area the re-tiling weighs.

Each replica gets one file `cpp/tests/parity_data/random/<replica>.json` in the stage-file form of stage_encoding.py,
with its arrays in .bin files next to it; make_stage_fixtures.py writes them, so `--check` finds stale ones. The draws
are exact on every platform (MT19937 and the 53-bit double use integer operations and exact scalings); only
`area ** 1.5` goes through the platform's `pow`, which is why its values are recorded too.
"""

import random
from pathlib import Path
from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.numeric_fixtures import FixtureContent, FixtureMaker, write_seeded_fixture_files

from image_to_bricks.packing.joint_retile import RETILE_MAX_CELLS, SIZE_WEIGHT_POWER

RANDOM_FOLDER_NAME = "random"
INPUT_SEED = 20261208  # the stream that draws the inputs (weight lists, which list each choice uses)
FULL_DRAW_COUNT = 10_000  # draws of the main streams (PLAN.md 4.2.1: first 10 000 draws of each replica)
SHORT_DRAW_COUNT = 100  # draws of the streams that only show the seeding of other seeds


class _UniformCall(NamedTuple):
    low: float
    high: float
    draw_count: int


class _UniformStream(NamedTuple):
    seed: int
    calls: list[_UniformCall]


TWO_PI = 2 * np.pi  # the high of stand.py
BASE_ZONE_PHASE_COUNT = 4  # stand.py PHASES_PER_ZONE: one uniform call per zone
BASE_ZONE_COUNT = 3


def _base_zone_stream(seed: int) -> _UniformStream:
    """Three zones' phases as stand.py draws them, then the rest of the first FULL_DRAW_COUNT draws in one call."""
    zone_calls = [_UniformCall(0.0, TWO_PI, BASE_ZONE_PHASE_COUNT)] * BASE_ZONE_COUNT
    rest = FULL_DRAW_COUNT - BASE_ZONE_PHASE_COUNT * BASE_ZONE_COUNT
    return _UniformStream(seed, [*zone_calls, _UniformCall(0.0, TWO_PI, rest)])


# Seeds: the package's default (1), the ends of numpy's range, the middle; one stream with low != 0 and high < low.
UNIFORM_STREAMS = (
    _base_zone_stream(1),
    _UniformStream(2**32 - 1, [_UniformCall(0.0, TWO_PI, FULL_DRAW_COUNT)]),
    *(_UniformStream(seed, [_UniformCall(0.0, TWO_PI, SHORT_DRAW_COUNT)]) for seed in (0, 7, 2**31)),
    _UniformStream(12345, [_UniformCall(-3.5, 1000.25, SHORT_DRAW_COUNT), _UniformCall(10.0, -2.0, SHORT_DRAW_COUNT)]),
)


def _legacy_random_state(_inputs_random: np.random.RandomState) -> FixtureContent:
    """np.random.RandomState(seed).uniform(low, high, draw_count), the calls of one stream one after the other."""
    draws = []
    for stream in UNIFORM_STREAMS:
        random_state = np.random.RandomState(stream.seed)
        stream_draws = [random_state.uniform(call.low, call.high, call.draw_count) for call in stream.calls]
        draws.append(np.concatenate(stream_draws))
    return {"streams": list(UNIFORM_STREAMS)}, {"draws": draws}


class _PythonRandomStream(NamedTuple):
    seed: int  # CPython seeds with abs(seed)
    random_count: int  # random() calls first
    weight_list_indices: NDArray[np.int32]  # then one choices call per entry, with the weight list of that index


WEIGHT_LIST_COUNT = 64
LARGEST_OPTION_COUNT = 20  # sizes that fit at one stud: the 13 standard ones plus stock sizes
# The package's seed (7), the ends of one and two key words, a negative seed (CPython takes abs).
FULL_PYTHON_SEEDS = (7, 2**40 + 3)
SHORT_PYTHON_SEEDS = (0, -7, 2**32 - 1, 2**32, 2**64 - 1)


def _random_weight_lists(inputs_random: np.random.RandomState) -> list[NDArray[np.float64]]:
    """Weight lists as joint_retile makes them: area ** SIZE_WEIGHT_POWER of the areas that fit (1 .. 30)."""
    weight_lists = []
    for _ in range(WEIGHT_LIST_COUNT):
        option_count = int(inputs_random.randint(1, LARGEST_OPTION_COUNT + 1, dtype=np.int64))
        areas = inputs_random.randint(1, RETILE_MAX_CELLS + 1, option_count, dtype=np.int64)
        weight_lists.append(np.array([int(area) ** SIZE_WEIGHT_POWER for area in areas], np.float64))
    return weight_lists


def _draw_python_stream(stream: _PythonRandomStream, weight_lists: list[NDArray[np.float64]]) -> tuple[object, object]:
    """random() random_count times, then choices(range(n), weights=...)[0] for each weight list index."""
    generator = random.Random(stream.seed)
    randoms = np.array([generator.random() for _ in range(stream.random_count)], np.float64)
    chosen = []
    for list_index in stream.weight_list_indices:
        weights = weight_lists[int(list_index)].tolist()
        chosen.append(generator.choices(range(len(weights)), weights=weights)[0])
    return randoms, np.array(chosen, np.int32)


def _python_random(inputs_random: np.random.RandomState) -> FixtureContent:
    """random.Random(seed): random() and choices with the weights of the joint re-tiling. The weight lists are stored
    one after the other (all_weights) with their sizes."""
    weight_lists = _random_weight_lists(inputs_random)
    full_indices = inputs_random.randint(0, WEIGHT_LIST_COUNT, FULL_DRAW_COUNT, dtype=np.int64).astype(np.int32)
    streams = [_PythonRandomStream(seed, FULL_DRAW_COUNT, full_indices) for seed in FULL_PYTHON_SEEDS]
    streams += [
        _PythonRandomStream(seed, SHORT_DRAW_COUNT, full_indices[:SHORT_DRAW_COUNT]) for seed in SHORT_PYTHON_SEEDS
    ]
    results = [_draw_python_stream(stream, weight_lists) for stream in streams]
    inputs = {
        "all_weights": np.concatenate(weight_lists),
        "weight_list_sizes": np.array([len(weights) for weights in weight_lists], np.int64),
        "streams": streams,
    }
    return inputs, {"randoms": [randoms for randoms, _ in results], "chosen": [chosen for _, chosen in results]}


def _power_three_halves(_inputs_random: np.random.RandomState) -> FixtureContent:
    """Python's area ** SIZE_WEIGHT_POWER (the platform's pow) for every area joint_retile can weigh."""
    areas = list(range(1, RETILE_MAX_CELLS + 1))
    powers = np.array([area**SIZE_WEIGHT_POWER for area in areas], np.float64)
    return {"values": np.array(areas, np.int64)}, {"powers": powers}


# file name -> (the Python function the outputs come from, the maker of inputs and output)
RANDOM_FIXTURE_MAKERS: dict[str, tuple[str, FixtureMaker]] = {
    "legacy_random_state": ("numpy.random.RandomState.uniform", _legacy_random_state),
    "python_random": ("random.Random", _python_random),
    "power_three_halves": ("int.__pow__", _power_three_halves),
}


def write_random_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/random/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / RANDOM_FOLDER_NAME
    folder.mkdir(parents=True)
    write_seeded_fixture_files(folder, RANDOM_FIXTURE_MAKERS, INPUT_SEED)
    return folder
