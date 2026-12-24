"""Parity fixtures of the C++ palette matching (`itb::colours`, `itb::numeric::opencv_kmeans`, P4.2): seeded inputs and
what image_to_bricks/colours/palette_matching.py and OpenCV make of them: `cv2.kmeans` with KMEANS_PP_CENTERS (also K
above the number of distinct points, so empty clusters are refilled, and every clamp of the criteria), `ciede2000`
(deviation D4: compared within a tolerance), `nearest_lego_color`, `enhance_colors`, `cluster_to_lego` and
`map_regions_to_lego`.

Every input is a seeded integer draw, scaled by `np.ldexp` where it needs fractions (no `standard_normal`, `exp`, `log`
or `power`). Apart from the CIEDE2000 distances, the outputs are the same on every platform: palette_matching.py
raises the float32 power in float64 and sorts the clusters stably, OpenCV's k-means runs its scalar float code, and the
region distances are OpenBLAS's sdot, which adds in double on every x86-64 kernel. make_stage_fixtures.py writes them,
so `--check` finds stale ones."""

import contextlib
import io
from collections.abc import Callable
from pathlib import Path
from typing import NamedTuple

import cv2
import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder

from image_to_bricks.colours import palette_matching
from image_to_bricks.consts import BLACK_ID, LEGO_RGB

PALETTE_FOLDER_NAME = "palette_matching"
MODULE = "image_to_bricks.colours.palette_matching"
KMEANS_FUNCTION = "cv2.kmeans"
SEED = 20261224
LAB_FRACTION_BITS = 12  # seeded Lab values are multiples of 2**-12
KMEANS_FRACTION_BITS = 6  # seeded k-means features are multiples of 2**-6
GRID_SHAPE = (6, 7, 8)  # [z, y, x] cells of the colour grids
SURFACE_PER_MILLE = 600  # share of masked cells
NEAREST_COLOUR_COUNT = 4000
# Group sizes of one case: numpy's default argsort (AVX2 / AVX-512) orders these equal sizes otherwise than a stable
# sort, and the colour limit of 7 then keeps other colours (found by a seeded search).
EQUAL_GROUP_SIZES = (1, 1, 1, 1, 3, 1, 3, 2, 2, 2, 1, 2)
EQUAL_GROUP_SHAPE = (1, 4, 5)
# Seed of 40 points with K 16: OpenCV's k-means++ sums the candidate distances in float blocks of 8, and a plain
# double sum picks other centres here (found by a seeded search; the other k-means cases miss it).
BLOCK_SUM_SEED = 0
CIEDE_ROW_COUNT = 300
CLUSTER_SETTINGS = (  # (name, k, allowed ids, max colours)
    ("default", 16, None, 8),
    ("no_limit", 16, None, 0),
    ("tight_limit", 12, None, 2),
    ("allowed_without_black", 16, [1, 2, 4, 5, 9], 3),
    ("allowed_with_black", 8, [1, 6, 7, 8, 20], 0),
    ("few_groups", 3, None, 8),
)

type ColourGrid = NDArray[np.uint8]
type BoolGrid = NDArray[np.bool_]


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    output: object


def _kmeans_record(
    points: NDArray[np.float32], k: int, criteria: tuple[int, float], attempts: int, seed: int
) -> _Record:
    """cv2.setRNGSeed(seed), then cv2.kmeans(points, k, None, (EPS + MAX_ITER, iterations, epsilon), attempts,
    KMEANS_PP_CENTERS)."""
    iterations, epsilon = criteria
    cv2.setRNGSeed(seed)
    term = (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, iterations, epsilon)
    compactness, labels, _ = cv2.kmeans(points, k, None, term, attempts, cv2.KMEANS_PP_CENTERS)
    inputs = {
        "points": points,
        "k": k,
        "iterations": iterations,
        "epsilon": epsilon,
        "attempts": attempts,
        "seed": seed,
    }
    return _Record(KMEANS_FUNCTION, inputs, (labels.ravel().astype(np.int32), compactness))  # (labels, compactness)


def _seeded_points(random: np.random.RandomState, count: int, spread: int) -> NDArray[np.float32]:
    """count points of three features: integer draws in [-spread, spread] times 2**-KMEANS_FRACTION_BITS."""
    draws = random.randint(-spread, spread + 1, (count, 3)).astype(np.float64)
    return np.ldexp(draws, -KMEANS_FRACTION_BITS).astype(np.float32)


def _kmeans_cases(random: np.random.RandomState) -> dict[str, _Record]:
    lab_like = _seeded_points(random, 900, 6400)
    return {
        "kmeans_package_call": _kmeans_record(lab_like, 16, (50, 0.2), 5, 0),
        "kmeans_many_points": _kmeans_record(_seeded_points(random, 3000, 6400), 16, (50, 0.2), 5, 0),
        "kmeans_few_distinct_points": _kmeans_record(_seeded_points(random, 200, 1), 20, (50, 0.2), 3, 0),
        "kmeans_one_cluster": _kmeans_record(lab_like, 1, (50, 0.2), 5, 7),
        "kmeans_epsilon_zero": _kmeans_record(lab_like, 8, (100, 0.0), 2, 12345),
        "kmeans_negative_epsilon_iterations_clamped": _kmeans_record(lab_like, 5, (500, -1.0), 1, 3),
        "kmeans_one_iteration_clamped_to_two": _kmeans_record(lab_like, 6, (1, 0.2), 4, 0),
        "kmeans_two_points": _kmeans_record(_seeded_points(random, 2, 64), 2, (50, 0.2), 5, 0),
        "kmeans_k_equals_points": _kmeans_record(_seeded_points(random, 24, 64), 24, (50, 0.2), 2, 0),
        "kmeans_float_blocks_of_the_centre_draw": _kmeans_record(
            _seeded_points(np.random.RandomState(BLOCK_SUM_SEED), 40, 6400), 16, (50, 0.2), 5, 0
        ),
    }


def _seeded_lab(random: np.random.RandomState, count: int) -> NDArray[np.float32]:
    """count Lab colours: L 0 .. 100, a and b -128 .. 127, multiples of 2**-LAB_FRACTION_BITS."""
    scale = 1 << LAB_FRACTION_BITS
    lightness = random.randint(0, 100 * scale + 1, count)
    chroma = random.randint(-128 * scale, 127 * scale + 1, (count, 2))
    return np.ldexp(np.column_stack([lightness, chroma]).astype(np.float64), -LAB_FRACTION_BITS).astype(np.float32)


def _ciede_cases(random: np.random.RandomState) -> dict[str, _Record]:
    palette_lab = palette_matching._PAL_LAB
    grey = _seeded_lab(random, 40)
    grey[:, 1:] = 0.0  # zero chroma: the hue terms take their C'1 * C'2 == 0 branches
    near_half_turn = np.array([[50, 40, 1], [50, -40, 1], [50, -40, -1], [60, 1, 40], [60, 1, -40]], np.float32)
    return {
        "ciede2000_seeded_against_palette": _Record(
            f"{MODULE}.ciede2000", {"lab1": _seeded_lab(random, CIEDE_ROW_COUNT), "lab2": palette_lab}, None
        ),
        "ciede2000_seeded_pairs": _Record(
            f"{MODULE}.ciede2000", {"lab1": _seeded_lab(random, 60), "lab2": _seeded_lab(random, 50)}, None
        ),
        "ciede2000_grey_and_half_turns": _Record(
            f"{MODULE}.ciede2000", {"lab1": np.vstack([grey, near_half_turn]), "lab2": palette_lab}, None
        ),
    }


def _with_ciede_outputs(records: dict[str, _Record]) -> dict[str, _Record]:
    return {
        name: record._replace(
            output=palette_matching.ciede2000(
                np.asarray(record.inputs["lab1"], np.float32), np.asarray(record.inputs["lab2"], np.float32)
            )
        )
        for name, record in records.items()
    }


def _nearest_cases(random: np.random.RandomState) -> dict[str, _Record]:
    palette_rgb = np.array(list(LEGO_RGB.values()), np.uint8)
    seeded = random.randint(0, 256, (NEAREST_COLOUR_COUNT, 3)).astype(np.uint8)
    medians = np.ldexp(random.randint(0, 511, (400, 3)).astype(np.float64), -1)  # numpy medians: whole or .5
    cases = {}
    for name, colours in (("seeded", seeded), ("palette", palette_rgb), ("medians", medians)):
        for allowed_name, allowed in (("all", None), ("subset", [1, 3, 6, 9, 20, 27])):
            ids = np.array([palette_matching.nearest_lego_color(rgb, allowed) for rgb in colours], np.int32)
            cases[f"nearest_{name}_{allowed_name}"] = _Record(
                f"{MODULE}.nearest_lego_color", {"rgb": colours, "allowed": allowed}, ids
            )
    return cases


def _seeded_mask(random: np.random.RandomState, share_per_mille: int) -> BoolGrid:
    return random.randint(0, 1000, GRID_SHAPE) < share_per_mille


def _patchy_colours(random: np.random.RandomState, base_count: int, jitter: int) -> ColourGrid:
    """A grid of base_count seeded colours laid out in slabs along x, each cell moved by up to jitter per channel."""
    bases = random.randint(0, 256, (base_count, 3))
    slab = (np.arange(GRID_SHAPE[2]) * base_count) // GRID_SHAPE[2]
    colours = np.broadcast_to(bases[slab], (*GRID_SHAPE, 3)).astype(np.int64)
    colours = colours + random.randint(-jitter, jitter + 1, colours.shape)
    return np.clip(colours, 0, 255).astype(np.uint8)


def _quiet(function: Callable[..., object], *arguments: object) -> object:
    """function(*arguments) with its printed lines dropped."""
    with contextlib.redirect_stdout(io.StringIO()):
        return function(*arguments)


def _grid_cases(random: np.random.RandomState) -> dict[str, _Record]:
    mask = _seeded_mask(random, SURFACE_PER_MILLE)
    noisy = random.randint(0, 256, (*GRID_SHAPE, 3)).astype(np.uint8)
    patchy = _patchy_colours(random, 6, 18)
    dark = _patchy_colours(random, 3, 6) // 6  # dark, nearly neutral groups: Black when allowed
    cases = {
        f"enhance_{name}": _Record(f"{MODULE}.enhance_colors", {"colors": grid, "mask": mask}, None)
        for name, grid in (("noisy", noisy), ("patchy", patchy), ("dark", dark))
    }
    for grid_name, grid in (("noisy", noisy), ("patchy", patchy), ("dark", dark)):
        for name, k, allowed, max_colours in CLUSTER_SETTINGS:
            inputs = {"colors": grid, "mask": mask, "k": k, "allowed_ids": allowed, "max_colours": max_colours}
            cases[f"cluster_{grid_name}_{name}"] = _Record(f"{MODULE}.cluster_to_lego", inputs, None)
    palette_rgb = np.array(list(LEGO_RGB.values()), np.uint8)[: len(EQUAL_GROUP_SIZES)]
    equal = np.repeat(palette_rgb, EQUAL_GROUP_SIZES, axis=0).reshape((*EQUAL_GROUP_SHAPE, 3))
    inputs = {"colors": equal, "mask": np.ones(EQUAL_GROUP_SHAPE, bool), "k": 16}
    cases["cluster_equal_sizes_cut_by_the_limit"] = _Record(
        f"{MODULE}.cluster_to_lego", {**inputs, "allowed_ids": None, "max_colours": 7}, None
    )
    for name, threshold, min_size, allowed in (("default", 35, 6, None), ("tight", 12, 3, [1, 2, 4, BLACK_ID])):
        inputs = {"rgb_colors": patchy, "grid": mask, "color_threshold": threshold, "min_region_size": min_size}
        cases[f"regions_{name}"] = _Record(f"{MODULE}.map_regions_to_lego", {**inputs, "allowed": allowed}, None)
    return cases


def _with_grid_outputs(records: dict[str, _Record]) -> dict[str, _Record]:
    functions: dict[str, Callable[..., object]] = {
        f"{MODULE}.enhance_colors": palette_matching.enhance_colors,
        f"{MODULE}.cluster_to_lego": palette_matching.cluster_to_lego,
        f"{MODULE}.map_regions_to_lego": palette_matching.map_regions_to_lego,
    }
    return {
        name: record._replace(output=_quiet(functions[record.function], *record.inputs.values()))
        for name, record in records.items()
    }


def cases() -> dict[str, _Record]:
    """Every case, by name."""
    random = np.random.RandomState(SEED)
    return {
        **_kmeans_cases(random),
        **_with_ciede_outputs(_ciede_cases(random)),
        **_nearest_cases(random),
        **_with_grid_outputs(_grid_cases(random)),
    }


def write_palette_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/palette_matching/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / PALETTE_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    for name, case in cases().items():
        record = {
            "function": case.function,
            "inputs": {key: encoder.encode(value, f"{name}.in.{key}") for key, value in case.inputs.items()},
            "inputs_after": {},
            "output": encoder.encode(case.output, f"{name}.out"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder
