"""Parity fixtures of the C++ colour sampling, part 1 (`itb::colours`, P4.1a): trimesh's `triangles.closest_point`,
`barycentric` of image_to_bricks/colours/colour_sampling.py, and the candidate triangles of the k-d tree of
`_surface_sampler` / `_colour_batch` for small synthetic meshes.

The closest-point cases put corners and points on a half-unit lattice (points exactly on the borders of the regions of
trimesh's method), on seeded unstructured draws (integers scaled by `np.ldexp`), on triangles whose first two corners
are equal (trimesh's segment branch), and next to trimesh's zero limit (`tol.zero`, one float step either side). The
barycentric cases use those closest points and triangles whose determinant lies one float step either side of
`DEGENERATE_TRIANGLE_AREA`.

The candidate cases record the nearest triangle centres in the order of deviation D3 (docs/cpp_port/DEVIATIONS.md): by
squared distance (added from x to z, as cKDTree adds it), then by proxy number. The writer checks that scipy's cKDTree
finds the same squared distances, so the cases differ from it only in the order of equal distances. The meshes have many
equal distances (a lattice, repeated triangles) and fewer triangles than candidates.

make_stage_fixtures.py writes them, so `--check` finds stale ones. Every input is exact (no `standard_normal`, `log` or
`exp`) and every output a product, sum or quotient of exact values, so the outputs are the same on every platform."""

from collections.abc import Callable
from pathlib import Path
from typing import NamedTuple

import numpy as np
import trimesh
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder
from scipy.spatial import cKDTree

from image_to_bricks.colours import colour_sampling

COLOUR_SAMPLING_FOLDER_NAME = "colour_sampling"
CLOSEST_POINT_FUNCTION = "trimesh.triangles.closest_point"
BARYCENTRIC_FUNCTION = "image_to_bricks.colours.colour_sampling.barycentric"
CANDIDATES_FUNCTION = "image_to_bricks.colours.colour_sampling._surface_sampler"
TRIMESH_ZERO = trimesh.constants.tol.zero
SEEDED_POINT_COUNT = 250  # points per seeded closest-point case
LATTICE_SIDE = 12  # vertices per side of the lattice mesh
QUERY_COUNT = 300  # sample points per candidate case
COORDINATE_FRACTION_BITS = 22  # random bits after the binary point of the seeded coordinates
COORDINATE_STEPS = 2**COORDINATE_FRACTION_BITS  # seeded coordinate steps per unit

type FloatArray = NDArray[np.float64]


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    output: object


def _closest_point_record(triangles: FloatArray, points: FloatArray) -> _Record:
    closest = trimesh.triangles.closest_point(triangles, points)
    return _Record(CLOSEST_POINT_FUNCTION, {"triangles": triangles, "points": points}, closest)


def _barycentric_record(triangles: FloatArray, points: FloatArray) -> _Record:
    weights = np.array(
        [colour_sampling.barycentric(point, *corners) for point, corners in zip(points, triangles, strict=True)]
    )
    return _Record(BARYCENTRIC_FUNCTION, {"triangles": triangles, "points": points}, weights)


def _lattice_triangles(seed: int) -> tuple[FloatArray, FloatArray]:
    """Corners and points on a half-unit lattice: many points lie exactly on a region border."""
    random = np.random.RandomState(seed)
    triangles = np.asarray(random.randint(-4, 5, (SEEDED_POINT_COUNT, 3, 3)) * 0.5, np.float64)
    points = np.asarray(random.randint(-6, 7, (SEEDED_POINT_COUNT, 3)) * 0.5, np.float64)
    return triangles, points


def _seeded_coordinates(random: np.random.RandomState, shape: tuple[int, ...], largest: int) -> FloatArray:
    """Coordinates in [-largest, largest) with 22 random bits after the binary point: integer draws scaled by
    np.ldexp (exact), so they are the same on every platform (`standard_normal` goes through the platform's `log`)."""
    mantissas = random.randint(-largest * COORDINATE_STEPS, largest * COORDINATE_STEPS, shape, dtype=np.int64)
    coordinates: FloatArray = np.ldexp(mantissas.astype(np.float64), -COORDINATE_FRACTION_BITS)
    return coordinates


def _unstructured_triangles(seed: int) -> tuple[FloatArray, FloatArray]:
    """Seeded corners and points without any structure."""
    random = np.random.RandomState(seed)
    triangles = _seeded_coordinates(random, (SEEDED_POINT_COUNT, 3, 3), 8)
    points = _seeded_coordinates(random, (SEEDED_POINT_COUNT, 3), 10)
    return triangles, points


def _collapsed_triangles(seed: int) -> tuple[FloatArray, FloatArray]:
    """Triangles whose first two corners are equal (a quarter of them all three), points before, on and past them."""
    triangles, points = _lattice_triangles(seed)
    triangles[:, 1] = triangles[:, 0]
    triangles[::4, 2] = triangles[::4, 0]
    return triangles, points


def _near_zero_limit_values() -> list[float]:
    """Values exactly on trimesh's zero limit, one float step either side of it, and 0."""
    values = [0.0]
    for limit in (TRIMESH_ZERO, -TRIMESH_ZERO):
        values += [limit, float(np.nextafter(limit, 0.0)), float(np.nextafter(limit, 2.0 * limit))]
    return values


def _zero_limit_triangles() -> tuple[FloatArray, FloatArray]:
    """A right and an obtuse triangle, each with each corner moved to the origin and in every corner order, and points
    whose x and y lie on, or one step either side of, the zero limit: the products of trimesh are then exactly those
    values. The obtuse corner makes the edge regions reachable with a product on the limit."""
    right = np.array([[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]])
    obtuse = np.array([[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [-1.0, 1.0, 0.0]])
    orders = ((0, 1, 2), (0, 2, 1), (1, 0, 2), (1, 2, 0), (2, 0, 1), (2, 1, 0))
    shapes = [(unit - unit[corner])[list(order)] for unit in (right, obtuse) for corner in range(3) for order in orders]
    limits = _near_zero_limit_values()
    points = [[x, y, 0.0] for x in limits for y in limits]
    triangles = np.array([shape for shape in shapes for _ in points])
    return triangles, np.array(points * len(shapes))


def _determinant_limit_triangles() -> tuple[FloatArray, FloatArray]:
    """Right triangles with legs 1 and t, t a few float steps either side of 1e-4: the determinant of `barycentric`
    is then on either side of DEGENERATE_TRIANGLE_AREA."""
    legs = [1e-4]
    for _ in range(4):
        legs = [float(np.nextafter(legs[0], 0.0)), *legs, float(np.nextafter(legs[-1], 1.0))]
    triangles = np.array([[[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, leg, 0.0]] for leg in legs])
    points = np.array([[0.25, leg / 4.0, 0.0] for leg in legs])
    return triangles, points


def _closest_point_cases() -> dict[str, _Record]:
    sources: dict[str, Callable[[], tuple[FloatArray, FloatArray]]] = {
        "lattice": lambda: _lattice_triangles(0),
        "unstructured": lambda: _unstructured_triangles(1),
        "collapsed": lambda: _collapsed_triangles(2),
        "zero_limit": _zero_limit_triangles,
    }
    cases: dict[str, _Record] = {}
    for name, source in sources.items():
        triangles, points = source()
        with np.errstate(divide="ignore", invalid="ignore"):
            closest = _closest_point_record(triangles, points)
        cases[f"closest_point_{name}"] = closest
        if name != "collapsed":  # barycentric of a segment is the degenerate branch, which determinant_limit covers
            cases[f"barycentric_{name}"] = _barycentric_record(triangles, np.asarray(closest.output))
    triangles, points = _determinant_limit_triangles()
    cases["barycentric_determinant_limit"] = _barycentric_record(triangles, points)
    return cases


def _canonical_candidates(centres: FloatArray, queries: FloatArray, count: int) -> NDArray[np.int64]:
    """The `count` nearest centres of each query, by squared distance (x, y, z added in that order), then by number."""
    rows = []
    for query in queries:
        difference = centres - query
        squared = (difference[:, 0] * difference[:, 0] + difference[:, 1] * difference[:, 1]) + (
            difference[:, 2] * difference[:, 2]
        )
        rows.append(np.lexsort((np.arange(len(centres)), squared))[:count])
    return np.array(rows, dtype=np.int64)


def _squared_distances(centres: FloatArray, queries: FloatArray, proxies: NDArray[np.int64]) -> FloatArray:
    difference = centres[proxies] - queries[:, None, :]
    squared: FloatArray = (difference[..., 0] * difference[..., 0] + difference[..., 1] * difference[..., 1]) + (
        difference[..., 2] * difference[..., 2]
    )
    return squared


def _candidates_record(vertices: FloatArray, faces: NDArray[np.int64], queries: FloatArray) -> _Record:
    """The candidate triangles of each query; fails unless cKDTree finds the same squared distances."""
    mesh = trimesh.Trimesh(vertices, faces, process=False)
    sampler = colour_sampling._surface_sampler(
        mesh, colour_sampling._MeshColours(faces, vertex_colours=np.zeros((len(vertices), 3), np.float32))
    )
    centres = mesh.vertices[faces[sampler.proxy_face_ids]].mean(axis=1)
    canonical = _canonical_candidates(centres, queries, sampler.candidate_count)
    _, scipy_proxies = cKDTree(centres).query(queries, k=sampler.candidate_count)
    scipy_proxies = np.asarray(scipy_proxies, np.int64).reshape(len(queries), -1)
    if not np.array_equal(
        _squared_distances(centres, queries, canonical), _squared_distances(centres, queries, scipy_proxies)
    ):
        raise AssertionError("cKDTree found other distances than the canonical candidates")
    output = sampler.proxy_face_ids[canonical]
    return _Record(CANDIDATES_FUNCTION, {"vertices": vertices, "faces": faces, "points": queries}, output)


def _lattice_mesh() -> tuple[FloatArray, NDArray[np.int64]]:
    """A flat square of unit right triangles: many centres at equal distances from lattice points."""
    columns, rows = np.meshgrid(np.arange(LATTICE_SIDE, dtype=np.float64), np.arange(LATTICE_SIDE, dtype=np.float64))
    vertices = np.stack([columns.ravel(), rows.ravel(), np.zeros(columns.size)], axis=1)
    faces = []
    for row in range(LATTICE_SIDE - 1):
        for column in range(LATTICE_SIDE - 1):
            corner = row * LATTICE_SIDE + column
            faces += [
                [corner, corner + 1, corner + LATTICE_SIDE],
                [corner + LATTICE_SIDE + 1, corner + LATTICE_SIDE, corner + 1],
            ]
    return vertices, np.array(faces, dtype=np.int64)


def _candidate_cases() -> dict[str, _Record]:
    random = np.random.RandomState(7)
    lattice_vertices, lattice_faces = _lattice_mesh()
    lattice_queries = np.asarray(random.randint(-2, 2 * LATTICE_SIDE + 1, (QUERY_COUNT, 3)) * 0.5, np.float64)
    lattice_queries[:, 2] = random.randint(-2, 3, QUERY_COUNT) * 0.5
    cloud_vertices = _seeded_coordinates(random, (150, 3), 10)
    cloud_faces = random.randint(0, 150, (200, 3)).astype(np.int64)
    cloud_queries = _seeded_coordinates(random, (QUERY_COUNT, 3), 12)
    repeated_faces = np.tile(lattice_faces[:20], (3, 1))
    repeated_queries: FloatArray = lattice_vertices[repeated_faces[:20]].mean(axis=1)
    few_faces = lattice_faces[:5]
    return {
        "candidates_lattice": _candidates_record(lattice_vertices, lattice_faces, lattice_queries),
        "candidates_seeded_cloud": _candidates_record(cloud_vertices, cloud_faces, cloud_queries),
        "candidates_repeated_triangles": _candidates_record(lattice_vertices, repeated_faces, repeated_queries),
        "candidates_fewer_triangles_than_candidates": _candidates_record(
            lattice_vertices, few_faces, lattice_queries[:50]
        ),
    }


def cases() -> dict[str, _Record]:
    """Every case of the folder, by name."""
    return {**_closest_point_cases(), **_candidate_cases()}


def write_colour_sampling_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/colour_sampling/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / COLOUR_SAMPLING_FOLDER_NAME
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
