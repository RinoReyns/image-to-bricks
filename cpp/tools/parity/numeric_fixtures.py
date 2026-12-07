"""Parity fixtures of the C++ numpy / scipy replicas whose result depends on the library's algorithm (`itb::numeric`):
seeded random arrays and what numpy / scipy compute from them, called the way the Python package calls them: numpy's
float sum, the region numbers of scipy's label, and the nearest cells (indices) of scipy's distance_transform_edt.
Helpers whose results any correct implementation matches (`//`, `%`, unique, bincount, convolve, dilation / erosion,
fill_holes) are proven by their C++ unit tests instead (docs/cpp_port/PLAN.md 5.1).

Each function gets one file `cpp/tests/parity_data/numeric/<function>.json` in the stage-file form of
stage_encoding.py ("function", "inputs", "inputs_after" (always empty), "output"), with its arrays in .bin files next to
it. make_stage_fixtures.py writes them, so `--check` finds stale ones. The inputs come from `np.random.RandomState`,
whose integer stream numpy keeps unchanged between versions. Only integer draws and exact float operations
(`np.ldexp`) make the inputs: `standard_normal` and `np.power` go through the platform's log / exp and gave other bits
on Windows than on Linux. So the files change only when the pinned numpy computes another output.
"""

from collections.abc import Callable, Mapping
from pathlib import Path
from typing import Any, NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.stage_encoding import FixtureEncoder
from scipy import ndimage

NUMERIC_FOLDER_NAME = "numeric"
RANDOM_SEED = 20261206  # every file starts its own stream with it: a new file changes no other

type FixtureContent = tuple[dict[str, object], dict[str, object]]  # (inputs, output), by name

# Lengths around numpy's pairwise sum boundaries: 8 accumulators, blocks of 128, halves rounded down to multiples of 8.
PAIRWISE_SUM_LENGTHS = (0, 1, 2, 7, 8, 9, 15, 16, 17, 127, 128, 129, 136, 255, 256, 257, 1000, 1031, 4096, 8193, 20011)
MANTISSA_LIMIT = 2**53  # integer mantissas below it are exact doubles
SMALLEST_BINARY_EXPONENT = -80  # values span 2^-80 .. 2^80 x 2^53, so the order of the additions shows in the result
LARGEST_BINARY_EXPONENT = 80
NEGATIVE_ZERO_LENGTHS = (5, 200)


def _pairwise_sum(random: np.random.RandomState) -> FixtureContent:
    """np.sum of whole float64 arrays (numpy's pairwise summation)."""
    arrays: list[NDArray[Any]] = []
    for length in PAIRWISE_SUM_LENGTHS:
        # int64 on every OS (numpy's default integer once differed on Windows); ldexp is exact
        mantissas = random.randint(-MANTISSA_LIMIT + 1, MANTISSA_LIMIT, length, dtype=np.int64)
        exponents = random.randint(SMALLEST_BINARY_EXPONENT, LARGEST_BINARY_EXPONENT + 1, length, dtype=np.int64)
        arrays.append(np.ldexp(mantissas.astype(np.float64), exponents.astype(np.int32)))
    arrays += [np.full(length, -0.0) for length in NEGATIVE_ZERO_LENGTHS]
    return {"arrays": arrays}, {"sums": np.array([np.sum(array) for array in arrays], np.float64)}


# The label calls of the package: (structure name, rank); "default" = no structure (scipy's side / face neighbours).
LABEL_CALLS = (("default", 2), ("cross", 2), ("ones", 2), ("default", 3), ("face", 3), ("ones", 3))
LABEL_MASKS_PER_CALL = 6
LARGEST_SIZE_BY_RANK = {2: 32, 3: 12}  # cells per axis; small enough for the 1 MB limit, large enough for many merges
SMALLEST_DENSITY_PERCENT = 5  # from scattered cells (many regions) to nearly full masks (few, merged regions)
LARGEST_DENSITY_PERCENT = 85
PERCENT = 100


class _LabelCall(NamedTuple):
    structure: str
    mask: NDArray[np.bool_]


class _LabelledRegions(NamedTuple):
    labels: NDArray[np.int32]
    region_count: int


def label_structure(name: str, rank: int) -> NDArray[np.bool_] | None:
    """The structure the package passes for that name (None = scipy's default)."""
    if name == "default":
        return None
    if name == "ones":
        return np.ones((3,) * rank, bool)
    side_neighbours: NDArray[np.bool_] = ndimage.generate_binary_structure(rank, 1)  # the package's cross / face
    return side_neighbours


def _random_mask(random: np.random.RandomState, rank: int) -> NDArray[np.bool_]:
    """Integer draws only (int64 on every OS): the same mask everywhere."""
    shape = tuple(int(size) for size in random.randint(1, LARGEST_SIZE_BY_RANK[rank] + 1, rank, dtype=np.int64))
    density = random.randint(SMALLEST_DENSITY_PERCENT, LARGEST_DENSITY_PERCENT + 1, dtype=np.int64)
    mask: NDArray[np.bool_] = random.randint(0, PERCENT, shape, dtype=np.int64) < density
    return mask


def _label(random: np.random.RandomState) -> FixtureContent:
    """ndimage.label of seeded random masks with every structure the package passes, 2D and 3D."""
    calls = [
        _LabelCall(name, _random_mask(random, rank)) for name, rank in LABEL_CALLS for _ in range(LABEL_MASKS_PER_CALL)
    ]
    results = []
    for call in calls:
        labels, count = ndimage.label(call.mask, structure=label_structure(call.structure, call.mask.ndim))
        results.append(_LabelledRegions(labels, int(count)))
    return {"calls": calls}, {"regions": results}


# distance_transform_edt(mask, return_indices=True), as the package calls it (3D, the distances unused). Ties are what
# the fixture is for: small grids, sparse and dense masks, and masks mirrored along every axis (cells halfway between
# mirrored cells outside the mask have two or more nearest ones).
EDT_MASKS_PER_KIND = 12
EDT_LARGEST_SIZE_BY_KIND = {"small": 5, "medium": 12}  # cells per axis
EDT_LARGEST_MIRRORED_HALF_SIZE = 6  # cells per axis of the drawn part; mirrored to at most 12
SMALLEST_EDT_DENSITY_PERCENT = 5  # share of cells in the mask: from many cells outside it to a few lone ones
LARGEST_EDT_DENSITY_PERCENT = 97
AXIS_COUNT = 3


def _random_edt_mask(random: np.random.RandomState, largest_size: int) -> NDArray[np.bool_]:
    """Integer draws only; at least one cell outside the mask (the package never calls it without one)."""
    shape = tuple(int(size) for size in random.randint(1, largest_size + 1, AXIS_COUNT, dtype=np.int64))
    density = random.randint(SMALLEST_EDT_DENSITY_PERCENT, LARGEST_EDT_DENSITY_PERCENT + 1, dtype=np.int64)
    mask: NDArray[np.bool_] = random.randint(0, PERCENT, shape, dtype=np.int64) < density
    outside_cell = random.randint(0, mask.size, dtype=np.int64)
    if mask.all():
        mask.flat[outside_cell] = False
    return mask


def _mirrored_edt_mask(random: np.random.RandomState) -> NDArray[np.bool_]:
    """A random mask mirrored along every axis, sharing the middle plane or not (odd or even sizes)."""
    mask = _random_edt_mask(random, EDT_LARGEST_MIRRORED_HALF_SIZE)
    for axis in range(AXIS_COUNT):
        shares_middle = bool(random.randint(0, 2, dtype=np.int64))
        mirrored = np.flip(mask, axis)
        if shares_middle:
            mirrored = np.delete(mirrored, 0, axis)
        mask = np.concatenate([mask, mirrored], axis=axis)
    return mask


def _distance_transform_edt(random: np.random.RandomState) -> FixtureContent:
    """The indices of ndimage.distance_transform_edt of seeded small, medium and mirrored 3D masks."""
    masks = [_random_edt_mask(random, EDT_LARGEST_SIZE_BY_KIND["small"]) for _ in range(EDT_MASKS_PER_KIND)]
    masks += [_random_edt_mask(random, EDT_LARGEST_SIZE_BY_KIND["medium"]) for _ in range(EDT_MASKS_PER_KIND)]
    masks += [_mirrored_edt_mask(random) for _ in range(EDT_MASKS_PER_KIND)]
    indices = [ndimage.distance_transform_edt(mask, return_indices=True)[1].astype(np.int32) for mask in masks]
    return {"masks": masks}, {"indices": indices}


# file name -> (the Python function the outputs come from, the maker of inputs and output)
FIXTURE_MAKERS: dict[str, tuple[str, Callable[[np.random.RandomState], FixtureContent]]] = {
    "pairwise_sum": ("numpy.sum", _pairwise_sum),
    "label": ("scipy.ndimage.label", _label),
    "distance_transform_edt": ("scipy.ndimage.distance_transform_edt", _distance_transform_edt),
}


def write_numeric_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/numeric/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / NUMERIC_FOLDER_NAME
    folder.mkdir(parents=True)
    for file_name, (function_name, make_content) in FIXTURE_MAKERS.items():
        encoder = FixtureEncoder(folder, {})
        inputs, output = make_content(np.random.RandomState(RANDOM_SEED))
        record = {
            "function": function_name,
            "inputs": _encode_by_name(encoder, inputs, f"{file_name}.inputs"),
            "inputs_after": {},
            "output": _encode_by_name(encoder, output, f"{file_name}.output"),
        }
        encoder.write_stage(file_name, record)
    return folder


def _encode_by_name(encoder: FixtureEncoder, value_by_name: Mapping[str, object], array_path: str) -> dict[str, object]:
    """A JSON object of the encoded values (encode itself writes a dict as a list of pairs)."""
    return {name: encoder.encode(value, f"{array_path}.{name}") for name, value in value_by_name.items()}
