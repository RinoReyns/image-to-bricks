"""Parity fixtures of the C++ `subdivide_to_size`, `voxelize_subdivide` and `fill_voxel_holes` (`itb::mesh`, P3.2a):
small synthetic meshes and what trimesh makes of them: the numbers of vertices and triangles after
`remesh.subdivide_to_size` (max edge half the pitch, at most 10 rounds), the matrix and origin of
`Trimesh.voxelized(pitch)`, and the matrix after `VoxelGrid.fill()`, or the error trimesh raises. The golden models are
covered by the stages of the golden cases (`voxelize_mesh` holds the mesh, `downsample_voxels` the
filled matrix); these cases add what the goldens do not show: each way a triangle is cut, the tie of the two
diagonals, vertices exactly half a cell from a cell centre, unused vertices, a zero-area triangle, a closed and an open
box, a decimal pitch, the pitch of a build without supersampling and the round limit.

Each case `<case>` of `cpp/tests/parity_data/voxels/cases.json` is in the stage-file form of stage_encoding.py, with its
arrays in the blob files next to it. Coordinates are integers, or integer draws scaled with `np.ldexp`, so the inputs
are exact; trimesh only adds, subtracts, multiplies, divides, takes square roots and rounds half to even, so the outputs
are the same on every platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

import itertools
from pathlib import Path
from typing import NamedTuple

import numpy as np
import trimesh
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder
from trimesh import remesh

VOXELS_FOLDER_NAME = "voxels"
RANDOM_SEED = 20261221
FINE_PITCH_MM = 8.0 / 3.0  # the pitch of the golden builds: STUD_MM / --voxel-supersample 3
STUD_PITCH_MM = 8.0  # the pitch of a build without supersampling
DECIMAL_PITCH_MM = 1.3
EDGE_FACTOR = 2.0  # trimesh's default: no edge longer than pitch / 2
MAX_ROUNDS = 10  # trimesh's default max_iter
DISPLACEMENT_BITS = 3  # bumps of the bumpy boxes are integers / 8 mm
LARGEST_DISPLACEMENT = 6  # ... up to 6 / 8 mm
Z_AXIS = 2
ALL_SIDES = tuple((axis, end) for axis in range(3) for end in (0, 1))  # (axis, 0 = low end / 1 = high end)
OPEN_TOP_SIDES = tuple(side for side in ALL_SIDES if side != (Z_AXIS, 1))
SQUARE_STEPS = ((0, 0), (1, 0), (1, 1), (0, 1))  # the corners of a square, in turn
LARGEST_RECORDED_TRIANGLE_COUNT = 4096  # the subdivided triangles of smaller cases are stored (72 bytes each)

type Vertices = NDArray[np.float64]
type Faces = NDArray[np.int64]


class _Case(NamedTuple):
    vertices: Vertices
    faces: Faces
    pitch: float


def _mesh(vertices: list[list[float]], faces: list[list[int]], pitch: float) -> _Case:
    return _Case(np.array(vertices, np.float64), np.array(faces, np.int64), pitch)


def _cut_cases() -> dict[str, _Case]:
    """One triangle per way subdivide_to_size cuts it (edges of 0.5 mm to 40 mm against the max edge 4/3 mm); the
    triangle (0, 0), (3, 0), (3, 1) has two long sides and is cut along a-q in one winding, along p-c in the other."""
    return {
        "short_edges": _mesh([[0.0, 0.0, 0.0], [0.5, 0.0, 0.0], [0.0, 0.5, 0.0]], [[0, 1, 2]], FINE_PITCH_MM),
        "one_long_side": _mesh([[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.5, 3.0, 0.0]], [[0, 1, 2]], FINE_PITCH_MM),
        "two_long_sides_cut_a_q": _mesh(
            [[0.0, 0.0, 0.0], [3.0, 0.0, 0.0], [3.0, 1.0, 0.0]], [[0, 2, 1]], FINE_PITCH_MM
        ),
        "two_long_sides_cut_p_c": _mesh(
            [[0.0, 0.0, 0.0], [3.0, 0.0, 0.0], [3.0, 1.0, 0.0]], [[0, 1, 2]], FINE_PITCH_MM
        ),
        "two_long_sides_equal_diagonals": _mesh(
            [[-0.5, 40.0, 0.0], [0.0, 0.0, 0.0], [0.5, 40.0, 0.0]], [[0, 1, 2]], FINE_PITCH_MM
        ),
        "three_long_sides": _mesh([[0.0, 0.0, 0.0], [40.0, 0.0, 0.0], [0.0, 30.0, 10.0]], [[0, 1, 2]], FINE_PITCH_MM),
        "shared_long_edge": _mesh(
            [[0.0, 0.0, 0.0], [0.0, 20.0, 0.0], [1.0, 10.0, 0.0], [-1.0, 10.0, 3.0]],
            [[0, 1, 2], [1, 0, 3]],
            FINE_PITCH_MM,
        ),
        "edge_exactly_half_pitch": _mesh(  # pitch 8: the side of 4 mm is not longer than the limit, so not cut
            [[0.0, 0.0, 0.0], [4.0, 0.0, 0.0], [2.0, 1.0, 0.0]], [[0, 1, 2]], STUD_PITCH_MM
        ),
        "zero_area_triangle": _mesh(
            [[0.0, 0.0, 0.0], [10.0, 0.0, 0.0], [25.0, 0.0, 0.0], [5.0, 5.0, 5.0]],
            [[0, 1, 2], [0, 0, 3]],
            FINE_PITCH_MM,
        ),
    }


def _limit_cases() -> dict[str, _Case]:
    """The round limit: this sliver needs 10 rounds with a long side of 1000 mm and 11 with one of 1300 mm (the
    diagonals of the triangles with two cut sides take one more round than the long side alone)."""
    return {
        "ten_rounds": _mesh([[0.0, 0.0, 0.0], [1000.0, 0.0, 0.0], [0.0, 1.0, 0.0]], [[0, 1, 2]], FINE_PITCH_MM),
        "eleven_rounds": _mesh([[0.0, 0.0, 0.0], [1300.0, 0.0, 0.0], [0.0, 1.0, 0.0]], [[0, 1, 2]], FINE_PITCH_MM),
    }


def _rounding_cases() -> dict[str, _Case]:
    """Vertices exactly half a cell from a centre (pitch 8: 4, 12, 20 mm, also negative) round half to even; the
    unused ones count too, as trimesh voxelises every vertex."""
    halves = [[4.0, -4.0, 12.0], [-12.0, 20.0, -20.0], [28.0, 36.0, -28.0]]
    triangle = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]
    return {
        "half_cells_round_to_even": _mesh(triangle + halves, [[0, 1, 2]], STUD_PITCH_MM),
        "unused_far_vertex": _mesh([*triangle, [-30.0, 50.0, 7.0]], [[0, 1, 2]], FINE_PITCH_MM),
    }


def _box_faces(divisions: int, sides: tuple[tuple[int, int], ...]) -> tuple[NDArray[np.int64], Faces]:
    """Integer corners of the given sides (axis, 0 or 1 for the low or high end) of a cube, each split into divisions x
    divisions squares of two triangles; returns (corner coordinates, faces)."""
    index_by_corner: dict[tuple[int, int, int], int] = {}
    faces: list[list[int]] = []

    def index_of(corner: tuple[int, int, int]) -> int:
        return index_by_corner.setdefault(corner, len(index_by_corner))

    for axis, end in sides:
        for first, second in itertools.product(range(divisions), repeat=2):
            square = []
            for step_first, step_second in SQUARE_STEPS:
                corner = [first + step_first, second + step_second]
                corner.insert(axis, end * divisions)
                square.append(index_of((corner[0], corner[1], corner[2])))
            faces += [[square[0], square[1], square[2]], [square[0], square[2], square[3]]]
    return np.array(list(index_by_corner), np.int64), np.array(faces, np.int64)


def _bumpy_box(
    random: np.random.RandomState, divisions: int, side_mm: float, sides: tuple[tuple[int, int], ...] = ALL_SIDES
) -> _Case:
    """A cube surface (of the given sides) whose corners are moved by random multiples of 1/8 mm (exact in binary)."""
    corners, faces = _box_faces(divisions, sides)
    bumps = random.randint(-LARGEST_DISPLACEMENT, LARGEST_DISPLACEMENT + 1, corners.shape, dtype=np.int64)
    scaled = corners.astype(np.float64) * (side_mm / divisions)
    return _Case(scaled + np.ldexp(bumps.astype(np.float64), -DISPLACEMENT_BITS), faces, FINE_PITCH_MM)


def _box_cases() -> dict[str, _Case]:
    """Closed boxes (fill makes them solid), an open one (its inside reaches the border: not filled), negative
    coordinates with a decimal pitch, and a box voxelised at the stud pitch."""
    random = np.random.RandomState(RANDOM_SEED)
    shifted = _bumpy_box(random, 3, 17.0)
    return {
        "closed_box": _bumpy_box(random, 2, 12.0),
        "closed_box_fine": _bumpy_box(random, 6, 30.0),
        "open_box": _bumpy_box(random, 4, 20.0, OPEN_TOP_SIDES),
        "negative_box_decimal_pitch": _Case(shifted.vertices - 25.0, shifted.faces, DECIMAL_PITCH_MM),
        "closed_box_stud_pitch": _bumpy_box(random, 4, 40.0)._replace(pitch=STUD_PITCH_MM),
    }


def _cases() -> dict[str, _Case]:
    return {**_cut_cases(), **_limit_cases(), **_rounding_cases(), **_box_cases()}


def _canonical_triangles(vertices: Vertices, faces: Faces) -> NDArray[np.float64]:
    """The triangles as corner positions (m, 3, 3), independent of the vertex numbering: each triangle turned (winding
    kept) so that its smallest corner (by x, then y, then z) comes first, and the triangles sorted the same way."""
    corners = vertices[faces]
    turned = np.empty_like(corners)
    for index, triangle in enumerate(corners):
        first = min(range(3), key=lambda corner: tuple(triangle[corner]))
        turned[index] = np.roll(triangle, -first, axis=0)
    order = np.lexsort(turned.reshape(len(turned), -1).T[::-1])
    return np.ascontiguousarray(turned[order])


def _trimesh_output(case: _Case) -> dict[str, object]:
    """What trimesh gives for the case, or the error it raises."""
    max_edge = case.pitch / EDGE_FACTOR
    try:
        vertices, faces = remesh.subdivide_to_size(case.vertices, case.faces, max_edge=max_edge, max_iter=MAX_ROUNDS)
    except ValueError as error:
        return {"error": str(error)}
    surface = trimesh.Trimesh(case.vertices, case.faces, process=False).voxelized(pitch=case.pitch)
    surface_matrix = np.array(surface.matrix, np.bool_)
    origin = np.array(surface.transform[:3, 3], np.float64)
    is_small = len(faces) <= LARGEST_RECORDED_TRIANGLE_COUNT
    return {
        "subdivided_vertex_count": len(vertices),
        "subdivided_triangle_count": len(faces),
        "subdivided_triangles": _canonical_triangles(vertices, faces) if is_small else None,
        "surface": surface_matrix,
        "origin": origin,
        "filled": np.array(surface.fill().matrix, np.bool_),
    }


def _encode_by_name(encoder: FixtureEncoder, value_by_name: dict[str, object], array_path: str) -> dict[str, object]:
    return {name: encoder.encode(value, f"{array_path}.{name}") for name, value in value_by_name.items()}


def write_voxel_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/voxels/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / VOXELS_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    for name, case in _cases().items():
        encoder = FixtureEncoder(pack, {})
        inputs: dict[str, object] = {"vertices": case.vertices, "faces": case.faces, "pitch": case.pitch}
        record = {
            "function": "trimesh Trimesh.voxelized(pitch), then VoxelGrid.fill()",
            "inputs": _encode_by_name(encoder, inputs, f"{name}.inputs"),
            "inputs_after": {},
            "output": _encode_by_name(encoder, _trimesh_output(case), f"{name}.output"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder
