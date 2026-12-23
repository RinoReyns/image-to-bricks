"""Parity fixtures of the C++ `rotate_mesh` and `scale_mesh` (`itb::mesh`, P3.1b): a GLB file, the angles and the stud
count, and the vertices that `image_to_bricks.mesh.loading` gives after the rotation and after the scale. The three
golden models are covered by the stages of the golden cases (the cases `rotate_mesh` and `scale_mesh`: 90 degrees
about X and 12 studs); these files add other angles, other stud counts, a mirrored and a non-uniformly scaled mesh, no
rotation at all, and the robot turned and scaled the way a build with other options would.

The folder `mesh_rotation` holds the case `rotation_matrices`: trimesh's `rotation_matrix(angle, axis, point=pivot)` for
many angles, axes and pivots, with the numpy sine and cosine of each angle. The C++ test builds the matrix from those
recorded sines and cosines, which makes it exact on every platform, and separately measures how far the platform's
`std::sin` and `std::cos` are from them (D2).

Each case `<case>` of `cpp/tests/parity_data/mesh_edits/cases.json` is in the stage-file form of stage_encoding.py, with
its arrays in the blob files next to it. The input is a GLB file that the C++ test loads itself: of the folder `mesh`
(mesh_fixtures.py) or of `tests/fixtures/public`. make_stage_fixtures.py writes them, so `--check` finds stale ones.

A case whose name starts with `trig_` turns by an angle that is no multiple of 90 degrees: numpy's sine and cosine are
the C library's of the platform, and libraries differ in the last bit (docs/cpp_port/DEVIATIONS.md D2), so the vertices
recorded on the reference machine differ by about 1e-14 millimetres on another platform. fixture_compare.py compares
those files within a tolerance. The other cases are exact on every platform.
"""

from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder
from trimesh.transformations import rotation_matrix

from image_to_bricks.mesh.loading import load_mesh, rotate_mesh, scale_mesh

MESH_EDITS_FOLDER_NAME = "mesh_edits"
MESH_ROTATION_FOLDER_NAME = "mesh_rotation"
RANDOM_SEED = 20261220
# Pivot coordinates: integers in +-4000 divided by 7 (exact IEEE division, the same on every platform).
PIVOT_RANGE = 4000
PIVOT_DIVISOR = 7.0
ROTATION_ANGLES_DEGREES = (
    30.0,
    45.0,
    60.0,
    -77.7,
    15.5,
    123.4,
    12.5,
    -33.0,
    7.25,
    359.0,
    0.001,
    200.3,
    90.0,
    180.0,
    270.0,
    -90.0,
)
UNIT_AXES = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
SYNTHETIC_GLB_FOLDER_NAME = "mesh"  # written by mesh_fixtures.py
PUBLIC_GLB_FOLDER_NAME = "public"  # tests/fixtures/public
TRIG_CASE_PREFIX = "trig_"


class _Case(NamedTuple):
    glb_folder: str  # SYNTHETIC_GLB_FOLDER_NAME or PUBLIC_GLB_FOLDER_NAME
    glb_name: str
    rotation_degrees: tuple[float, float, float] | None  # None: rotate_mesh is not called
    target_studs: int | None  # None: scale_mesh is not called


def _cases() -> dict[str, _Case]:
    synthetic = SYNTHETIC_GLB_FOLDER_NAME
    return {
        "right_angles": _Case(synthetic, "matrix_exact.glb", (90.0, 180.0, -90.0), None),
        "right_angles_then_scale": _Case(synthetic, "trs_exact.glb", (0.0, 270.0, 90.0), 5),
        "no_rotation": _Case(synthetic, "parent_child.glb", (0.0, -0.0, 0.0), None),
        "scale_one_stud": _Case(synthetic, "matrix_blender.glb", None, 1),
        "scale_twelve_studs": _Case(synthetic, "trs_exact.glb", None, 12),
        "scale_mirrored": _Case(synthetic, "mirror_x.glb", None, 40),
        "scale_decimal": _Case(synthetic, "trs_decimal.glb", None, 7),
        "trig_all_axes": _Case(synthetic, "parent_child.glb", (30.0, 45.0, 60.0), None),
        "trig_negative_and_decimal": _Case(synthetic, "trs_decimal.glb", (-77.7, 15.5, 123.4), None),
        "trig_then_scale": _Case(synthetic, "trs_decimal.glb", (12.5, 0.0, -33.0), 20),
        "trig_robot_then_scale": _Case(PUBLIC_GLB_FOLDER_NAME, "robot.glb", (90.0, 0.0, 30.0), 40),
    }


def _glb_path(case: _Case, parity_data_dir: Path, public_fixtures_dir: Path) -> Path:
    is_synthetic = case.glb_folder == SYNTHETIC_GLB_FOLDER_NAME
    root = parity_data_dir / SYNTHETIC_GLB_FOLDER_NAME if is_synthetic else public_fixtures_dir
    return root / case.glb_name


def _vertices_of_each_step(case: _Case, glb_path: Path) -> Mapping[str, NDArray[np.float64] | None]:
    """The vertices after rotate_mesh and after scale_mesh, None for a step the case does not take."""
    mesh = load_mesh(str(glb_path))
    after_rotate = None
    if case.rotation_degrees is not None:
        mesh = rotate_mesh(mesh, *case.rotation_degrees)
        after_rotate = np.asarray(mesh.vertices, np.float64)
    after_scale = None
    if case.target_studs is not None:
        mesh = scale_mesh(mesh, case.target_studs)
        after_scale = np.asarray(mesh.vertices, np.float64)
    return {"vertices_after_rotate": after_rotate, "vertices_after_scale": after_scale}


def _record_of(
    case: _Case,
    vertices_by_step: Mapping[str, NDArray[np.float64] | None],
    encoder: FixtureEncoder,
    name: str,
) -> dict[str, object]:
    rotation: Sequence[float] | None = case.rotation_degrees
    return {
        "function": "image_to_bricks.mesh.loading.rotate_mesh, then scale_mesh",
        "inputs": {
            "glb_folder": case.glb_folder,
            "glb_name": case.glb_name,
            "rotation_degrees": None if rotation is None else list(rotation),
            "target_studs_xy": case.target_studs,
        },
        "inputs_after": {},
        "output": {
            step: encoder.encode(vertices, f"{name}.output.{step}") for step, vertices in vertices_by_step.items()
        },
    }


def write_mesh_edit_fixtures(parity_data_dir: Path, public_fixtures_dir: Path) -> Path:
    """Write parity_data_dir/mesh_edits/ (which must not exist yet) from the GLB files of parity_data_dir/mesh (written
    first by write_mesh_fixtures) and of public_fixtures_dir; returns that folder."""
    folder = parity_data_dir / MESH_EDITS_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    for name, case in _cases().items():
        glb_path = _glb_path(case, parity_data_dir, public_fixtures_dir)
        encoder = FixtureEncoder(pack, {})
        record = _record_of(case, _vertices_of_each_step(case, glb_path), encoder, name)
        encoder.write_stage(name, record)
    pack.finish()
    return folder


def write_rotation_matrix_fixture(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/mesh_rotation/ (which must not exist yet): the rotation matrices of trimesh for every
    angle about every axis, each with its own random pivot, and the numpy sine and cosine of the angles."""
    folder = parity_data_dir / MESH_ROTATION_FOLDER_NAME
    folder.mkdir(parents=True)
    generator = np.random.RandomState(RANDOM_SEED)
    angles = [float(np.deg2rad(np.float64(degrees))) for degrees in ROTATION_ANGLES_DEGREES for _ in UNIT_AXES]
    axis_indices = [axis for _ in ROTATION_ANGLES_DEGREES for axis in range(len(UNIT_AXES))]
    pivots = generator.randint(-PIVOT_RANGE, PIVOT_RANGE, size=(len(angles), 3)).astype(np.float64) / PIVOT_DIVISOR
    matrices = [
        rotation_matrix(angle, UNIT_AXES[axis], point=pivot)
        for angle, axis, pivot in zip(angles, axis_indices, pivots, strict=True)
    ]
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    record = {
        "function": "trimesh.transformations.rotation_matrix",
        "inputs": {
            "angle_radians": encoder.encode(np.array(angles, np.float64), "rotation_matrices.angle_radians"),
            "axis_index": encoder.encode(np.array(axis_indices, np.int64), "rotation_matrices.axis_index"),
            "pivot": encoder.encode(pivots, "rotation_matrices.pivot"),
        },
        "inputs_after": {},
        "output": {
            "matrices": encoder.encode(np.array(matrices, np.float64), "rotation_matrices.matrices"),
            "sines": encoder.encode(np.sin(np.array(angles, np.float64)), "rotation_matrices.sines"),
            "cosines": encoder.encode(np.cos(np.array(angles, np.float64)), "rotation_matrices.cosines"),
        },
    }
    encoder.write_stage("rotation_matrices", record)
    pack.finish()
    return folder
