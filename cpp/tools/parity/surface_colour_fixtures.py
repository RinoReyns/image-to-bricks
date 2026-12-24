"""Parity fixtures of the C++ colour sampling, part 2 (`itb::colours`, P4.1b): small synthetic grids and meshes and what
image_to_bricks/colours/colour_sampling.py makes of them: `_face_sample_points`, `_sample_surface_rgb` (closest mesh
point, texture or vertex-colour lookup, the float32 best distance per cell), `_fill_missing_data` (--missing-rgb) and
`fill_from_nearest`.

The meshes are subdivided boxes whose vertices are moved by seeded integer draws scaled by `np.ldexp`, one with
texture coordinates outside [0, 1) (np.mod) and a texture with and without baseColorFactor (also one whose channels are
all 0 or 1, which colour_sampling.py multiplies by 255), one with vertex colours, one with fewer triangles than
candidates, and an unmoved box where face points lie at equal distances from the surface (the first sample of a cell
keeps it). The grids are blocks with seeded holes, so faces inside the block and on the border of the grid are exposed.

The candidate triangles of every face point are checked against deviation D3 (docs/cpp_port/DEVIATIONS.md): the writer
fails unless scipy's cKDTree returns the same lists as the D3 order, so the outputs do not depend on the order of equal
distances. Every input is exact (no `standard_normal`, `log` or `exp`) and the Python code adds without BLAS, so the
outputs are the same on every platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

import contextlib
import io
from collections.abc import Callable
from pathlib import Path
from typing import NamedTuple

import numpy as np
import trimesh
from numpy.typing import NDArray
from parity.colour_sampling_fixtures import canonical_candidates
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder
from PIL import Image
from scipy.spatial import cKDTree

from image_to_bricks.colours import colour_sampling
from image_to_bricks.mesh.voxelize import surface_mask
from image_to_bricks.options import ColourOptions

SURFACE_COLOURS_FOLDER_NAME = "surface_colours"
FACE_POINTS_FUNCTION = "image_to_bricks.colours.colour_sampling._face_sample_points"
COLOUR_AT_FUNCTION = "image_to_bricks.colours.colour_sampling._MeshColours.colour_at"
SAMPLE_FUNCTION = "image_to_bricks.colours.colour_sampling._sample_surface_rgb"
MISSING_FUNCTION = "image_to_bricks.colours.colour_sampling._fill_missing_data"
FILL_FUNCTION = "image_to_bricks.colours.colour_sampling.fill_from_nearest"
GRID_SHAPE = (5, 6, 7)  # [z, y, x] cells of the sampled grids
PITCH = np.array([1.0, 0.75, 1.25])  # cell size along x, y, z
HOLES_PER_MILLE = 250  # share of the block's cells taken out
VERTEX_FRACTION_BITS = 10  # seeded vertex moves are multiples of 2**-10
LARGEST_VERTEX_MOVE = 96  # in steps of 2**-10 (below a tenth of a cell)
UV_FRACTION_BITS = 20  # seeded texture coordinates are multiples of 2**-20
UV_RANGE = (-1.5, 2.5)  # texture coordinates from here (np.mod folds them into [0, 1))
TEXTURE_SIZE = (9, 7)  # rows, columns of the seeded texture
MISSING_GREY = (128, 128, 128)
MISSING_TOLERANCE_COLOURS = (  # differences from MISSING_GREY on and next to the limit of 28
    (28, 0, 0),
    (0, -28, 0),
    (24, 8, 12),
    (-24, -8, 12),
    (29, 0, 0),
    (24, 8, 13),
    (0, 0, 0),
)
FILL_SHAPE = (6, 7, 8)
MISSING_SURFACE_PER_MILLE = 700  # surface share of the --missing-rgb grid
NEAR_GREY_PER_MILLE = 400  # share of its cells coloured near the grey
SPARSE_SOURCE_PER_MILLE = 80  # source share of the fill grids
FILL_TARGET_PER_MILLE = 600  # target share of the fill grids
TILT_FRACTION_BITS = 40  # the tilt of the float32 case is a multiple of 2**-40
TILT_SEARCH_STEPS = 4096
FAR_TRIANGLE_SHIFT = np.array([0.0, 0.0, 64.0])
# A frame of decimal values (not exact in binary): the face centres of Python round where a shortcut would not.
INEXACT_ORIGIN = np.array([-1.7, 2.9, -0.45])
INEXACT_PITCH = np.array([0.1, 0.3, 0.7])
SEAM_POINT_COUNT = 400  # colour_at points whose u is exactly a whole number when added from the left
SEAM_UV_FRACTION_BITS = 18  # the seeded texture coordinates of the seam points are multiples of 2**-18
WEIGHT_FRACTION_BITS = 30  # seeded barycentric weights: draws of 30 bits, divided by their sum
WRAP_POINT_COUNT = 100  # colour_at points whose u, added from the left, wraps to exactly 1.0
WRAP_SEARCH_STEPS = 64
BLEND_POINT_COUNT = 400  # colour_at points of the vertex-colour blend
WHITE_BLEND_COUNT = 100  # of them, triangles whose three corners are white
# Moves the grid of the unmoved box off its centre, so no two triangle centres lie at equal distances from a face
# point, while the faces of an edge cell towards -x and -y lie at equal distances from the box.
EQUAL_DISTANCE_SHIFT = np.ldexp(np.array([5.0, 5.0, 7.0]), -9)

type BoolGrid = NDArray[np.bool_]
type FloatArray = NDArray[np.float64]


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    output: object


class _ColouredMesh(NamedTuple):
    """The arrays of a mesh with its colour source, as the fixture stores them (None = not given)."""

    vertices: FloatArray
    faces: NDArray[np.int64]
    vertex_colours: NDArray[np.uint8] | None = None
    uv: FloatArray | None = None
    texture: NDArray[np.uint8] | None = None
    base_colour_factor: NDArray[np.uint8] | None = None


def _frame(shift: FloatArray | None = None) -> colour_sampling.VoxelFrame:
    """The frame whose cells fill the box of _box_mesh: centred on the origin (moved by shift), PITCH per cell."""
    extent = np.array(GRID_SHAPE[::-1], dtype=np.float64) * PITCH
    origin = -extent / 2.0 + PITCH / 2.0
    return colour_sampling.VoxelFrame(origin if shift is None else origin + shift, PITCH.copy())


def _box_mesh(subdivisions: int) -> tuple[FloatArray, NDArray[np.int64]]:
    """A box around the grid's cells, each subdivision splitting every triangle in four (exact midpoints)."""
    extent = np.array(GRID_SHAPE[::-1], dtype=np.float64) * PITCH
    mesh = trimesh.creation.box(extents=extent)
    for _ in range(subdivisions):
        mesh = mesh.subdivide()
    return np.asarray(mesh.vertices, np.float64), np.asarray(mesh.faces, np.int64)


def _moved(vertices: FloatArray, random: np.random.RandomState) -> FloatArray:
    """The vertices moved by seeded multiples of 2**-VERTEX_FRACTION_BITS."""
    steps = random.randint(-LARGEST_VERTEX_MOVE, LARGEST_VERTEX_MOVE + 1, vertices.shape)
    moved: FloatArray = vertices + np.ldexp(steps.astype(np.float64), -VERTEX_FRACTION_BITS)
    return moved


def _block_with_holes(random: np.random.RandomState) -> BoolGrid:
    grid: BoolGrid = ~_seeded_mask(random, GRID_SHAPE, HOLES_PER_MILLE)
    return grid


def _seeded_uv(random: np.random.RandomState, vertex_count: int) -> FloatArray:
    low, high = (int(limit * 2**UV_FRACTION_BITS) for limit in UV_RANGE)
    uv: FloatArray = np.ldexp(random.randint(low, high, (vertex_count, 2)).astype(np.float64), -UV_FRACTION_BITS)
    return uv


def _trimesh_of(coloured: _ColouredMesh) -> trimesh.Trimesh:
    """The trimesh mesh the pipeline would load: texture visuals with a PBR material, or vertex colours."""
    if coloured.texture is None:
        return trimesh.Trimesh(coloured.vertices, coloured.faces, vertex_colors=coloured.vertex_colours, process=False)
    material = trimesh.visual.material.PBRMaterial(
        baseColorTexture=Image.fromarray(coloured.texture, "RGB"), baseColorFactor=coloured.base_colour_factor
    )
    visual = trimesh.visual.TextureVisuals(uv=coloured.uv, material=material)
    return trimesh.Trimesh(coloured.vertices, coloured.faces, visual=visual, process=False)


def _fail_unless_candidates_follow_d3(sampler: colour_sampling._SurfaceSampler, points: FloatArray) -> None:
    """The outputs must not depend on the order of equal distances: cKDTree's lists must be the D3 lists."""
    centres = sampler.mesh.vertices[sampler.colours.faces[sampler.proxy_face_ids]].mean(axis=1)
    count = sampler.candidate_count
    _, scipy_proxies = cKDTree(centres).query(points, k=count)
    scipy_proxies = np.asarray(scipy_proxies, np.int64).reshape(len(points), -1)
    if not np.array_equal(scipy_proxies, canonical_candidates(centres, points, count)):
        raise AssertionError("a face point has equal candidate distances in another order than D3")


def _face_points(grid: BoolGrid, frame: colour_sampling.VoxelFrame) -> tuple[FloatArray, NDArray[np.int64]]:
    """The face points of the surface of grid and the cell of each, as arrays."""
    points, cells = colour_sampling._face_sample_points(grid, surface_mask(grid), frame)
    return np.asarray(points, np.float64), np.asarray(cells, np.int64)


def _face_points_record(grid: BoolGrid, frame: colour_sampling.VoxelFrame) -> _Record:
    inputs: dict[str, object] = {
        "grid": grid,
        "surface": surface_mask(grid),
        "origin": frame.origin,
        "pitch": frame.pitch,
    }
    return _Record(FACE_POINTS_FUNCTION, inputs, _face_points(grid, frame))


def _sample_records(
    name: str, coloured: _ColouredMesh, grid: BoolGrid, frame: colour_sampling.VoxelFrame
) -> dict[str, _Record]:
    """The face points and the sampled RGB of one grid and mesh."""
    face_points = _face_points_record(grid, frame)
    points, _ = _face_points(grid, frame)
    mesh = _trimesh_of(coloured)
    sampler = colour_sampling._surface_sampler(mesh, colour_sampling._prepare_visual_data(mesh))
    _fail_unless_candidates_follow_d3(sampler, points)
    surface = surface_mask(grid)
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        colours = colour_sampling._sample_surface_rgb(grid, surface, sampler, frame)
    sample_inputs = {**face_points.inputs, **coloured._asdict()}
    return {f"face_points_{name}": face_points, f"sample_{name}": _Record(SAMPLE_FUNCTION, sample_inputs, colours)}


def _distance_to_triangle(corners: FloatArray, point: FloatArray) -> float:
    """The distance `_colour_batch` finds from point to the triangle."""
    closest = trimesh.triangles.closest_point(corners[None], point[None])
    return float(np.linalg.norm(closest - point[None], axis=1)[0])


def _tilted_plane_triangle(tilt: float) -> FloatArray:
    """A triangle in the plane x + (1 + tilt) y = -2, next to the cell [-0.5, 0.5]^3 (exact corners)."""
    corners = [(-3.0, -2.0), (1.0, -2.0), (-1.0, 3.0)]  # (y, z)
    return np.array([[-2.0 - (1.0 + tilt) * y, y, z] for y, z in corners])


def _float32_distance_mesh() -> _ColouredMesh:
    """One cell and one triangle, tilted so that the cell's face towards -y is nearer than its face towards -x (which
    comes first) by less than the rounding of a float32: the cell keeps the colour of the face towards -x."""
    towards_x, towards_y = np.array([-0.5, 0.0, 0.0]), np.array([0.0, -0.5, 0.0])
    for steps in range(1, TILT_SEARCH_STEPS):
        corners = _tilted_plane_triangle(float(np.ldexp(steps, -TILT_FRACTION_BITS)))
        first, later = _distance_to_triangle(corners, towards_x), _distance_to_triangle(corners, towards_y)
        if float(np.float32(first)) <= later < first:
            # A second, far triangle: colour_sampling.py fails on a mesh of one triangle (cKDTree's answer for
            # k = 1 has no candidate axis).
            vertices = np.concatenate([corners, corners + FAR_TRIANGLE_SHIFT])
            colours = np.array([[255, 0, 0, 255], [0, 255, 0, 255], [0, 0, 255, 255]] * 2, np.uint8)
            return _ColouredMesh(vertices, np.array([[0, 1, 2], [3, 4, 5]], np.int64), vertex_colours=colours)
    raise AssertionError("no tilt puts the nearer face within float32 rounding of the first")


def _sample_cases() -> dict[str, _Record]:
    random = np.random.RandomState(11)
    box_vertices, box_faces = _box_mesh(subdivisions=2)
    vertex_count = len(box_vertices)
    vertices = _moved(box_vertices, random)
    texture = random.randint(0, 256, (*TEXTURE_SIZE, 3)).astype(np.uint8)
    uv = _seeded_uv(random, vertex_count)
    rgba = random.randint(0, 256, (vertex_count, 4)).astype(np.uint8)
    few_vertices, few_faces = _box_mesh(subdivisions=0)
    meshes = {
        "vertex_colours": _ColouredMesh(vertices, box_faces, vertex_colours=rgba),
        "texture_with_factor": _ColouredMesh(
            vertices, box_faces, uv=uv, texture=texture, base_colour_factor=np.array([200, 128, 255, 255], np.uint8)
        ),
        "texture_without_factor": _ColouredMesh(vertices, box_faces, uv=uv, texture=texture),
        "texture_factor_of_ones": _ColouredMesh(
            vertices, box_faces, uv=uv, texture=texture, base_colour_factor=np.array([1, 0, 1, 255], np.uint8)
        ),
        "fewer_triangles_than_candidates": _ColouredMesh(
            _moved(few_vertices, random), few_faces, vertex_colours=rgba[: len(few_vertices)]
        ),
    }
    cases: dict[str, _Record] = {}
    for name, coloured in meshes.items():
        cases.update(_sample_records(name, coloured, _block_with_holes(random), _frame()))
    unmoved = _ColouredMesh(box_vertices, box_faces, vertex_colours=rgba)
    grid = np.ones(GRID_SHAPE, dtype=bool)
    cases.update(_sample_records("equal_distances", unmoved, grid, _frame(EQUAL_DISTANCE_SHIFT)))
    inexact = colour_sampling.VoxelFrame(INEXACT_ORIGIN, INEXACT_PITCH)
    cases["face_points_inexact_frame"] = _face_points_record(_block_with_holes(random), inexact)
    one_cell = colour_sampling.VoxelFrame(np.zeros(3), np.ones(3))
    cases.update(
        _sample_records("float32_best_distance", _float32_distance_mesh(), np.ones((1, 1, 1), dtype=bool), one_cell)
    )
    return cases


def _left_sum(uv: FloatArray, weights: FloatArray) -> float:
    return float(uv[0] * weights[0] + uv[1] * weights[1] + uv[2] * weights[2])


def _seeded_weights(random: np.random.RandomState) -> FloatArray:
    draws = np.ldexp(random.randint(1, 2**WEIGHT_FRACTION_BITS, 3).astype(np.float64), -WEIGHT_FRACTION_BITS)
    weights: FloatArray = draws / draws.sum()
    return weights


def _seam_point(random: np.random.RandomState) -> tuple[FloatArray, FloatArray] | None:
    """Texture coordinates and weights whose u, added from the left, is exactly a whole number while another order
    of the sum is not (np.mod then gives 0 instead of almost 1: the first column instead of the last); None when the
    draw finds none."""
    weights = _seeded_weights(random)
    uv = np.ldexp(random.randint(-(2**20), 2**20, (3, 2)).astype(np.float64), -SEAM_UV_FRACTION_BITS)
    whole = float(np.round(_left_sum(uv[:, 0], weights)))
    uv[2, 0] = (whole - uv[0, 0] * weights[0] - uv[1, 0] * weights[1]) / weights[2]
    for _ in range(8):
        left = _left_sum(uv[:, 0], weights)
        if left == whole:
            other_order = float(uv[0, 0] * weights[0] + (uv[1, 0] * weights[1] + uv[2, 0] * weights[2]))
            return (uv, weights) if other_order != whole else None
        uv[2, 0] = np.nextafter(uv[2, 0], np.inf if (left < whole) == (weights[2] > 0) else -np.inf)
    return None


def _wrap_point(random: np.random.RandomState) -> tuple[FloatArray, FloatArray] | None:
    """Texture coordinates and weights whose u, added from the left, is a negative number so small that np.mod gives
    exactly 1.0 (the last column); None when the draw finds none."""
    weights = _seeded_weights(random)
    uv = np.ldexp(random.randint(-(2**20), 2**20, (3, 2)).astype(np.float64), -SEAM_UV_FRACTION_BITS)
    uv[2, 0] = -(uv[0, 0] * weights[0] + uv[1, 0] * weights[1]) / weights[2]
    for _ in range(WRAP_SEARCH_STEPS):
        left = _left_sum(uv[:, 0], weights)
        if np.mod(left, 1.0) == 1.0:
            return uv, weights
        smaller = left >= 0.0
        uv[2, 0] = np.nextafter(uv[2, 0], -np.inf if smaller == (weights[2] > 0) else np.inf)
    return None


def _found_points(
    random: np.random.RandomState,
    find: Callable[[np.random.RandomState], tuple[FloatArray, FloatArray] | None],
    count: int,
) -> tuple[FloatArray, FloatArray]:
    """count points of find, as (texture coordinates of the corners (3 count, 2), weights (count, 3))."""
    corner_uv: list[FloatArray] = []
    weights: list[FloatArray] = []
    while len(weights) < count:
        found = find(random)
        if found is not None:
            corner_uv.append(found[0])
            weights.append(found[1])
    return np.concatenate(corner_uv), np.array(weights)


def _colour_at_record(coloured: _ColouredMesh, weights: FloatArray) -> _Record:
    """colour_at of triangle i = vertices (3i, 3i + 1, 3i + 2) at weights[i]."""
    mesh = _trimesh_of(coloured)
    mesh_colours = colour_sampling._prepare_visual_data(mesh)
    output = np.array(
        [mesh_colours.colour_at(face, point) for face, point in zip(coloured.faces, weights, strict=True)]
    ).astype(np.uint8)
    return _Record(COLOUR_AT_FUNCTION, {**coloured._asdict(), "weights": weights}, output)


def _colour_at_cases() -> dict[str, _Record]:
    random = np.random.RandomState(14)
    seam_uv, seam_weights = _found_points(random, _seam_point, SEAM_POINT_COUNT)
    wrap_uv, wrap_weights = _found_points(random, _wrap_point, WRAP_POINT_COUNT)
    texture = random.randint(0, 256, (*TEXTURE_SIZE, 3)).astype(np.uint8)
    factor = np.array([255, 77, 128, 255], np.uint8)

    def textured(uv: FloatArray) -> _ColouredMesh:
        faces = np.arange(len(uv), dtype=np.int64).reshape(-1, 3)
        return _ColouredMesh(np.zeros((len(uv), 3)), faces, uv=uv, texture=texture, base_colour_factor=factor)

    blend_count = 3 * BLEND_POINT_COUNT
    extremes = np.array([0, 1, 254, 255], np.uint8)[random.randint(0, 4, (blend_count, 4))]
    extremes[: 3 * WHITE_BLEND_COUNT] = 255  # weights adding up to just below 1 give 254.99..., truncated to 254
    blend = _ColouredMesh(
        np.zeros((blend_count, 3)), np.arange(blend_count, dtype=np.int64).reshape(-1, 3), vertex_colours=extremes
    )
    blend_weights = np.array([_seeded_weights(random) for _ in range(BLEND_POINT_COUNT)])
    return {
        "colour_at_texture_seams": _colour_at_record(textured(seam_uv), seam_weights),
        "colour_at_texture_wrap_to_one": _colour_at_record(textured(wrap_uv), wrap_weights),
        "colour_at_vertex_blend": _colour_at_record(blend, blend_weights),
    }


def _seeded_mask(random: np.random.RandomState, shape: tuple[int, ...], share_per_mille: int) -> BoolGrid:
    """A seeded mask with about share_per_mille / 1000 of its cells set (integer draws: the same on every platform)."""
    mask: BoolGrid = random.randint(0, 1000, shape) < share_per_mille
    return mask


def _missing_record(colours: NDArray[np.uint8], surface: BoolGrid, missing_rgb: tuple[int, int, int] | None) -> _Record:
    options = ColourOptions(missing_rgb=missing_rgb)
    with contextlib.redirect_stdout(io.StringIO()):
        output = colour_sampling._fill_missing_data(colours, surface, options, colour_sampling.ColourDebug())
    return _Record(MISSING_FUNCTION, {"colours": colours, "surface": surface, "missing_rgb": missing_rgb}, output)


def _missing_cases() -> dict[str, _Record]:
    random = np.random.RandomState(12)
    surface = _seeded_mask(random, FILL_SHAPE, MISSING_SURFACE_PER_MILLE)
    colours = random.randint(0, 256, (*FILL_SHAPE, 3)).astype(np.uint8)
    near_grey = _seeded_mask(random, FILL_SHAPE, NEAR_GREY_PER_MILLE)
    differences = np.array(MISSING_TOLERANCE_COLOURS)[random.randint(0, len(MISSING_TOLERANCE_COLOURS), FILL_SHAPE)]
    colours[near_grey] = (np.array(MISSING_GREY) + differences[near_grey]).astype(np.uint8)
    all_grey = np.broadcast_to(np.array(MISSING_GREY, np.uint8), colours.shape).copy()
    return {
        "missing_rgb_limits": _missing_record(colours, surface, MISSING_GREY),
        "missing_rgb_not_given": _missing_record(colours, surface, None),
        "missing_rgb_everywhere": _missing_record(all_grey, surface, MISSING_GREY),
    }


def _fill_record(values: NDArray[np.uint8], source: BoolGrid, target: BoolGrid) -> _Record:
    output = colour_sampling.fill_from_nearest(values, source, target)
    return _Record(FILL_FUNCTION, {"values": values, "source_mask": source, "target_mask": target}, output)


def _fill_cases() -> dict[str, _Record]:
    random = np.random.RandomState(13)
    rgb = random.randint(0, 256, (*FILL_SHAPE, 3)).astype(np.uint8)
    ids = random.randint(1, 30, FILL_SHAPE).astype(np.uint8)
    sparse = _seeded_mask(random, FILL_SHAPE, SPARSE_SOURCE_PER_MILLE)
    target = _seeded_mask(random, FILL_SHAPE, FILL_TARGET_PER_MILLE)
    single = np.zeros(FILL_SHAPE, dtype=bool)
    single[2, 3, 4] = True
    empty = np.zeros(FILL_SHAPE, dtype=bool)
    return {
        "fill_rgb_sparse_source": _fill_record(rgb, sparse, target),
        "fill_ids_sparse_source": _fill_record(ids, sparse, np.ones(FILL_SHAPE, dtype=bool)),
        "fill_ids_single_source": _fill_record(ids, single, target),
        "fill_rgb_no_source": _fill_record(rgb, empty, target),
    }


def cases() -> dict[str, _Record]:
    """Every case of the folder, by name."""
    return {**_colour_at_cases(), **_sample_cases(), **_missing_cases(), **_fill_cases()}


def write_surface_colour_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/surface_colours/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / SURFACE_COLOURS_FOLDER_NAME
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
