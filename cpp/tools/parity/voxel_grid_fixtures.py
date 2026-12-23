"""Parity fixtures of the C++ `reconnect_pieces`, `downsample_voxels`, `voxelize_mesh`, `hollow_to_shell` and
`surface_mask` (`itb::mesh`, P3.2b): small synthetic grids and what image_to_bricks/mesh/voxelize.py makes of them. The
golden models cover the main path (supersample 3, the thin rule, hollow with shells 1 and 2); these cases add what they
do not show: size ties and long searches of `_reconnect`, an empty grid, no thin rule, a thin threshold at or above
the threshold with and without a box, a box without its own threshold, box bounds that are negative, past the end or
empty, counts exactly on each threshold, fine cells half a coarse cell from a centre (round half to even), a thin cell
that touches a thick one only at a corner, `voxelize_mesh` without supersampling, and shells of 0, 1, 2 and 3 cells.

Each case `<case>` of `cpp/tests/parity_data/voxel_grids/cases.json` is in the stage-file form of stage_encoding.py,
with its arrays in the blob files next to it; "function" names the Python function. Grids are seeded integer draws and
the meshes have integer corners, so the inputs are exact and the outputs use only exact arithmetic and rounding half to
even: the same on every platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

import contextlib
import io
from collections.abc import Callable
from functools import partial
from pathlib import Path
from typing import NamedTuple

import numpy as np
import trimesh
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder

from image_to_bricks.mesh import voxelize
from image_to_bricks.options import VoxelOptions

VOXEL_GRIDS_FOLDER_NAME = "voxel_grids"
RANDOM_SEED = 20261221
STUD_PITCH_MM = 8.0
DECIMAL_PITCH_MM = 1.3
RECONNECT_SHAPE = (7, 6, 8)  # [x, y, z] cells of the seeded reconnect cases
RECONNECT_SEEDS = (0, 1, 8, 29, 55, 65)  # grids that show the size tie (1, 8, 29) and the step order (55, 65)
ALLOWED_SHARE = 0.55  # share of cells a gentler threshold passes, in the seeded reconnect cases
KEPT_SHARE = 0.35  # share of those that the strict threshold keeps
STRAY_SHARE = 0.04  # share of kept cells outside the allowed ones (a box can make the thin threshold the stricter)
HOLLOW_SHELLS = (-1, 0, 1, 2, 3)  # Python counts values below 1 as 1
BLOB_SHARE = 0.7  # filled share of the seeded hollow and surface grids

type BoolGrid = NDArray[np.bool_]
type CountGrid = NDArray[np.int64]


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    output: object


def _seeded(seed: int) -> np.random.RandomState:
    return np.random.RandomState(RANDOM_SEED + seed)


def _reconnect_grids(seed: int) -> tuple[BoolGrid, BoolGrid]:
    """(kept, allowed): seeded cells of a gentler threshold, some of them kept, plus a few kept cells outside them."""
    random = np.random.RandomState(seed)
    allowed = random.random_sample(RECONNECT_SHAPE) < ALLOWED_SHARE
    kept = allowed & (random.random_sample(RECONNECT_SHAPE) < KEPT_SHARE)
    kept |= random.random_sample(RECONNECT_SHAPE) < STRAY_SHARE
    return kept, allowed


def _reconnect_record(kept: BoolGrid, allowed: BoolGrid) -> _Record:
    output = voxelize._reconnect(kept, allowed)
    return _Record("image_to_bricks.mesh.voxelize._reconnect", {"final": kept, "allowed": allowed}, output)


def _reconnect_cases() -> dict[str, _Record]:
    return {f"reconnect_seed_{seed}": _reconnect_record(*_reconnect_grids(seed)) for seed in RECONNECT_SEEDS}


def _fine_from_counts(counts: CountGrid, cells_per_axis: int, seed: int) -> BoolGrid:
    """A fine [x, y, z] grid with exactly counts[c] filled cells in coarse cell c, chosen at random; coarse cell c holds
    the fine cells c * N .. c * N + N - 1 of each axis (see _aligned_origin)."""
    random = _seeded(seed)
    fine = np.zeros(tuple(size * cells_per_axis for size in counts.shape), np.bool_)
    block_size = cells_per_axis**3
    for coarse_cell in np.argwhere(counts > 0):
        chosen = random.permutation(block_size)[: int(counts[tuple(coarse_cell)])]
        block = np.zeros(block_size, np.bool_)
        block[chosen] = True
        starts = coarse_cell * cells_per_axis
        stops = starts + cells_per_axis
        fine[starts[0] : stops[0], starts[1] : stops[1], starts[2] : stops[2]] = block.reshape((cells_per_axis,) * 3)
    return fine


def _aligned_origin(cells_per_axis: int, pitch: float) -> NDArray[np.float64]:
    """The fine origin that puts fine cells c * N .. c * N + N - 1 into coarse cell c (rint never meets a tie)."""
    fine_pitch = pitch / cells_per_axis
    return np.full(3, -(cells_per_axis - 1) / 2 * fine_pitch, np.float64)


def _downsample_record(fine: BoolGrid, origin: NDArray[np.float64], pitch: float, voxel: VoxelOptions) -> _Record:
    fine_pitch = pitch / voxel.supersample  # as voxelize_mesh passes it
    output = voxelize.downsample_voxels(fine, origin, fine_pitch, pitch, voxel)
    inputs = {"fine": fine, "fine_origin": origin, "fine_pitch": fine_pitch, "pitch": pitch, "voxel": voxel}
    return _Record("image_to_bricks.mesh.voxelize.downsample_voxels", inputs, output)


def _counts_case(counts: CountGrid, voxel: VoxelOptions, seed: int) -> _Record:
    """downsample_voxels of a fine grid built from coarse counts, N = voxel.supersample, pitch 8."""
    fine = _fine_from_counts(counts, voxel.supersample, seed)
    return _downsample_record(fine, _aligned_origin(voxel.supersample, STUD_PITCH_MM), STUD_PITCH_MM, voxel)


def _threshold_counts() -> CountGrid:
    """Coarse counts for N = 2 (8 sub-cells): a thick core of 4 (exactly 0.5), lone cells of exactly 2 and 1 (0.25 and
    0.125), cells of 3 next to the core, one just under each limit, and a cell of 2 that touches the core only at a
    corner."""
    counts = np.zeros((6, 5, 6), np.int64)
    counts[1:3, 1:3, 1:3] = 4
    counts[3, 1, 1] = 3  # face neighbour of the core: under 0.5, not kept as thin either
    counts[3, 3, 3] = 2  # corner neighbour of the core: the cube dilation removes it
    counts[5, 0, 5] = 2  # lone, exactly the thin limit
    counts[5, 4, 0] = 1  # lone, exactly the box limit, under the thin one
    counts[0, 4, 5] = 1
    counts[5, 4, 5] = 2
    return counts


def _box_cases() -> dict[str, _Record]:
    """The thin rule with a box: bounds as Python slices of the coarse grid [z, y, x] (6 x 5 x 6 here)."""
    counts = _threshold_counts()
    boxes = {
        "inside": (slice(4, 6), slice(3, 5), slice(0, 6)),
        "negative_bounds": (slice(-6, -4), slice(-3, 5), slice(-1, 6)),
        "past_the_end": (slice(-100, 100), slice(4, 50), slice(5, 9)),
        "start_after_stop": (slice(5, 2), slice(0, 5), slice(0, 6)),
        "asymmetric": (slice(0, 1), slice(0, 5), slice(5, 6)),
    }
    cases: dict[str, _Record] = {}
    for name, box in boxes.items():
        voxel = VoxelOptions(supersample=2, threshold=0.5, thin_threshold=0.25, box=box, box_threshold=0.125)
        cases[f"downsample_box_{name}"] = _counts_case(counts, voxel, seed=1)
    return cases


def _threshold_cases() -> dict[str, _Record]:
    """The early returns and the limits of each threshold."""
    counts = _threshold_counts()
    one_third = np.zeros((3, 3, 3), np.int64)
    one_third[0, 0, 0] = 9  # (1/3) * 27 is exactly 9.0
    one_third[2, 2, 2] = 8
    every_box = (slice(0, 6), slice(0, 5), slice(0, 6))
    options = {
        "on_the_limits": VoxelOptions(supersample=2, threshold=0.5, thin_threshold=0.25),
        "no_thin_rule": VoxelOptions(supersample=2, threshold=0.5, thin_threshold=None),
        "thin_equal_to_threshold": VoxelOptions(supersample=2, threshold=0.5, thin_threshold=0.5),
        "thin_above_threshold": VoxelOptions(supersample=2, threshold=0.25, thin_threshold=0.5),
        "thin_above_threshold_with_box": VoxelOptions(
            supersample=2, threshold=0.25, thin_threshold=0.5, box=every_box, box_threshold=0.125
        ),
        "box_without_its_threshold": VoxelOptions(supersample=2, threshold=0.5, thin_threshold=0.25, box=every_box),
        "box_threshold_above_thin": VoxelOptions(
            supersample=2, threshold=0.5, thin_threshold=0.25, box=every_box, box_threshold=0.5
        ),
    }
    cases = {f"downsample_{name}": _counts_case(counts, voxel, seed=2) for name, voxel in options.items()}
    cases["downsample_one_third_of_27"] = _counts_case(
        one_third, VoxelOptions(supersample=3, threshold=1 / 3, thin_threshold=None), seed=3
    )
    return cases


def _random_fine(shape: tuple[int, int, int], share: float, seed: int) -> BoolGrid:
    fine: BoolGrid = _seeded(seed).random_sample(shape) < share
    return fine


def _grid_cases() -> dict[str, _Record]:
    """Seeded fine grids: the thresholds of the golden builds, fine cells exactly half a coarse cell from a centre
    (fine pitch 4, pitch 8, origin 0), a negative origin with a decimal pitch, and an empty grid."""
    golden = VoxelOptions(supersample=3, threshold=0.4, thin_threshold=0.2)
    blade = VoxelOptions(supersample=3, threshold=0.4, thin_threshold=0.05)
    half = VoxelOptions(supersample=2, threshold=0.5, thin_threshold=0.25)
    decimal_origin = np.array([-13.0, 2.6, -0.65], np.float64)
    return {
        "downsample_seeded_golden_thresholds": _downsample_record(
            _random_fine((15, 12, 18), 0.3, 4), np.zeros(3), STUD_PITCH_MM, golden
        ),
        "downsample_seeded_blade_thresholds": _downsample_record(
            _random_fine((15, 12, 18), 0.15, 5), np.zeros(3), STUD_PITCH_MM, blade
        ),
        "downsample_half_cell_ties": _downsample_record(
            _random_fine((9, 8, 10), 0.5, 6), np.zeros(3), STUD_PITCH_MM, half
        ),
        "downsample_negative_origin_decimal_pitch": _downsample_record(
            _random_fine((12, 9, 15), 0.3, 7), decimal_origin, DECIMAL_PITCH_MM, golden
        ),
        "downsample_empty": _downsample_record(np.zeros((3, 3, 3), np.bool_), np.zeros(3), STUD_PITCH_MM, golden),
    }


def _block_with_fin() -> trimesh.Trimesh:
    """A block of 24 x 16 x 40 mm with a fin of 0.5 x 30 x 30 mm two cells beside it: the fin is thin at the stud
    pitch, and far enough from the block that the thin rule keeps it."""
    block = trimesh.creation.box(extents=(24.0, 16.0, 40.0))
    fin = trimesh.creation.box(extents=(0.5, 30.0, 30.0))
    fin.apply_translation((30.0, 4.0, 2.0))
    vertices = np.vstack([block.vertices, fin.vertices])
    faces = np.vstack([block.faces, fin.faces + len(block.vertices)])
    return trimesh.Trimesh(vertices=vertices, faces=faces, process=False)


def _voxelize_cases() -> dict[str, _Record]:
    mesh = _block_with_fin()
    options = {
        "voxelize_without_supersampling": VoxelOptions(supersample=1),
        "voxelize_supersample_3": VoxelOptions(supersample=3, threshold=0.4, thin_threshold=0.2),
        "voxelize_supersample_3_no_thin_cells": VoxelOptions(supersample=3, threshold=0.4, thin_threshold=0.4),
        "voxelize_supersample_3_with_box": VoxelOptions(
            supersample=3,
            threshold=0.4,
            thin_threshold=0.4,
            box=(slice(0, 4), slice(0, 6), slice(-2, 9)),
            box_threshold=0.02,
        ),
    }
    cases: dict[str, _Record] = {}
    for name, voxel in options.items():
        with contextlib.redirect_stdout(io.StringIO()):
            output = voxelize.voxelize_mesh(mesh, STUD_PITCH_MM, voxel)
        inputs = {"mesh": mesh, "pitch": STUD_PITCH_MM, "voxel": voxel}
        cases[name] = _Record("image_to_bricks.mesh.voxelize.voxelize_mesh", inputs, output)
    return cases


def _blob(shape: tuple[int, int, int], seed: int) -> BoolGrid:
    blob: BoolGrid = _seeded(seed).random_sample(shape) < BLOB_SHARE
    return blob


def _grid_function_cases(
    prefix: str, function_name: str, compute: Callable[[BoolGrid], BoolGrid], extra_inputs: dict[str, object]
) -> dict[str, _Record]:
    """One case per test grid [z, y, x]: a seeded blob, a solid block, one layer and one cell."""
    grids = {
        "seeded_blob": _blob((6, 7, 8), 8),
        "solid_block": np.ones((5, 6, 7), np.bool_),
        "one_layer": _blob((1, 6, 7), 9),
        "one_cell": np.ones((1, 1, 1), np.bool_),
    }
    cases: dict[str, _Record] = {}
    for name, grid in grids.items():
        with contextlib.redirect_stdout(io.StringIO()):
            output = compute(grid)
        cases[f"{prefix}_{name}"] = _Record(function_name, {"grid": grid, **extra_inputs}, output)
    return cases


def _hollow_cases() -> dict[str, _Record]:
    cases: dict[str, _Record] = {}
    for shell in HOLLOW_SHELLS:
        cases |= _grid_function_cases(
            f"hollow_shell_{shell}".replace("-", "minus_"),
            "image_to_bricks.mesh.voxelize.voxels_to_lego_units",
            partial(voxelize.voxels_to_lego_units, hollow=True, shell_thickness_studs=shell),
            {"hollow": True, "shell_thickness_studs": shell},
        )
    return cases


def _surface_cases() -> dict[str, _Record]:
    return _grid_function_cases("surface", "image_to_bricks.mesh.voxelize.surface_mask", voxelize.surface_mask, {})


def cases() -> dict[str, _Record]:
    """Every case by name."""
    return {
        **_reconnect_cases(),
        **_threshold_cases(),
        **_box_cases(),
        **_grid_cases(),
        **_voxelize_cases(),
        **_hollow_cases(),
        **_surface_cases(),
    }


def write_voxel_grid_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/voxel_grids/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / VOXEL_GRIDS_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    for name, case in cases().items():
        encoder = FixtureEncoder(pack, {})
        record = {
            "function": case.function,
            "inputs": {key: encoder.encode(value, f"{name}.in.{key}") for key, value in case.inputs.items()},
            "inputs_after": {},
            "output": encoder.encode(case.output, f"{name}.out"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder
