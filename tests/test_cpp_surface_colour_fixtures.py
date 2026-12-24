"""cpp/tools/parity/surface_colour_fixtures.py: the face points, colour lookups, sampled colours and fills of
colour_sampling.py (parity_data/surface_colours), checked against the committed files and against what the cases are
meant to show. Needs trimesh."""

import os
import subprocess
import sys
from functools import cache
from pathlib import Path
from typing import Any

import numpy as np
import support
import trimesh
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.stage_encoding import read_fixture_array, read_stage_record
from parity.surface_colour_fixtures import (
    COLOUR_AT_FUNCTION,
    FACE_POINTS_FUNCTION,
    FILL_FUNCTION,
    MISSING_FUNCTION,
    MISSING_GREY,
    SAMPLE_FUNCTION,
    SURFACE_COLOURS_FOLDER_NAME,
    cases,
    write_surface_colour_fixtures,
)

from image_to_bricks.colours import colour_sampling

OTHER_CPU_BLAS_KERNEL = "Nehalem"  # an OpenBLAS kernel every x86-64 CPU runs, whose matrix products add differently
COMMITTED_FOLDER = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / SURFACE_COLOURS_FOLDER_NAME
SQUARED_MISSING_LIMIT = colour_sampling.MISSING_TOL**2
JUST_PAST_MISSING_LIMIT = colour_sampling.MISSING_TOL + 1
FACE_TOWARDS_X = 2  # _face_sample_points: top, bottom, -x, +x, -y, +y
FACE_TOWARDS_Y = 4


@cache
def _fresh_folder() -> Path:
    return write_surface_colour_fixtures(Path(support.make_temp_dir("surface_colours_fresh")))


def _array(name: str, *path: str | int) -> NDArray[Any]:
    folder = _fresh_folder()
    entry: Any = read_stage_record(folder, name)
    for key in path:
        entry = entry[key]
    return read_fixture_array(folder, entry)


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_FOLDER, _fresh_folder()) == [], (
        "cpp/tests/parity_data/surface_colours is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = write_surface_colour_fixtures(Path(support.make_temp_dir("surface_colours_second")))
    assert describe_stale_fixtures(_fresh_folder(), second) == []


def test_another_openblas_kernel_writes_the_same_bytes() -> None:
    """A matrix product's last bit depends on the OpenBLAS kernel of the CPU: colour_at must not use one."""
    folder = support.make_temp_dir("surface_colours_other_kernel")
    script = (
        "import sys; from pathlib import Path; sys.path.insert(0, sys.argv[1]);"
        "from parity.surface_colour_fixtures import write_surface_colour_fixtures;"
        "write_surface_colour_fixtures(Path(sys.argv[2]))"
    )
    tools_folder = os.path.join(support.PROJECT_DIR, "cpp", "tools")
    environment = {**os.environ, "OPENBLAS_CORETYPE": OTHER_CPU_BLAS_KERNEL}
    subprocess.run(
        [sys.executable, "-c", script, tools_folder, folder], cwd=support.PROJECT_DIR, env=environment, check=True
    )
    assert describe_stale_fixtures(_fresh_folder(), Path(folder) / SURFACE_COLOURS_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    assert {case.function for case in cases().values()} == {
        COLOUR_AT_FUNCTION,
        FACE_POINTS_FUNCTION,
        SAMPLE_FUNCTION,
        MISSING_FUNCTION,
        FILL_FUNCTION,
    }


def test_the_seam_points_are_whole_numbers_when_added_from_the_left() -> None:
    uv = _array("colour_at_texture_seams", "inputs", "uv").reshape(-1, 3, 2)
    weights = _array("colour_at_texture_seams", "inputs", "weights")
    left = (uv[:, 0, 0] * weights[:, 0] + uv[:, 1, 0] * weights[:, 1]) + uv[:, 2, 0] * weights[:, 2]
    right = uv[:, 0, 0] * weights[:, 0] + (uv[:, 1, 0] * weights[:, 1] + uv[:, 2, 0] * weights[:, 2])
    assert np.all(left == np.round(left))
    assert np.all(right != left)


def test_the_wrap_points_give_exactly_one() -> None:
    uv = _array("colour_at_texture_wrap_to_one", "inputs", "uv").reshape(-1, 3, 2)
    weights = _array("colour_at_texture_wrap_to_one", "inputs", "weights")
    left = (uv[:, 0, 0] * weights[:, 0] + uv[:, 1, 0] * weights[:, 1]) + uv[:, 2, 0] * weights[:, 2]
    assert np.all(np.mod(left, 1.0) == 1.0)


def test_white_blends_truncate_to_254_and_255() -> None:
    assert set(np.unique(_array("colour_at_vertex_blend", "output")[:100])) == {254, 255}


def test_the_texture_coordinates_wrap_around() -> None:
    uv = _array("sample_texture_with_factor", "inputs", "uv")
    assert (uv < 0.0).any() and (uv >= 1.0).any()


def _sample_distances(name: str) -> tuple[NDArray[np.float64], NDArray[np.int64]]:
    """The distance of each face point to the mesh as `_colour_batch` finds it, and the cell of each point."""
    vertices = _array(f"sample_{name}", "inputs", "vertices")
    faces = _array(f"sample_{name}", "inputs", "faces")
    points = _array(f"face_points_{name}", "output", 0)
    mesh = trimesh.Trimesh(vertices, faces, process=False)
    sampler = colour_sampling._surface_sampler(
        mesh, colour_sampling._MeshColours(faces, vertex_colours=np.zeros((len(vertices), 3), np.float32))
    )
    count = sampler.candidate_count
    _, proxies = sampler.tree.query(points, k=count)
    triangles = vertices[faces[sampler.proxy_face_ids[proxies].reshape(-1)]]
    repeated = np.repeat(points, count, axis=0)
    closest = trimesh.triangles.closest_point(triangles, repeated)
    distances = np.linalg.norm(closest - repeated, axis=1).reshape(-1, count).min(axis=1)
    return distances, _array(f"face_points_{name}", "output", 1)


def test_the_equal_distance_case_has_cells_whose_later_points_tie() -> None:
    """`distance >= best` keeps the first of equal samples: cells with two points at one float32 distance."""
    distances, cells = _sample_distances("equal_distances")
    kept = distances.astype(np.float32)
    pairs = {(tuple(cell), float(distance)) for cell, distance in zip(cells.tolist(), kept, strict=True)}
    assert len(pairs) < len(cells)


def test_the_float32_case_has_a_nearer_later_face_within_float32_rounding() -> None:
    """The cell keeps its best distance as float32: the nearer face towards -y does not replace the face towards -x."""
    distances, _ = _sample_distances("float32_best_distance")
    towards_x, towards_y = distances[FACE_TOWARDS_X], distances[FACE_TOWARDS_Y]
    assert float(np.float32(towards_x)) <= towards_y < towards_x


def test_the_missing_case_has_colours_on_both_sides_of_the_limit() -> None:
    colours = _array("missing_rgb_limits", "inputs", "colours").astype(np.int64)
    surface = _array("missing_rgb_limits", "inputs", "surface")
    squared = set(((colours - MISSING_GREY) ** 2).sum(axis=-1)[surface].tolist())
    assert {SQUARED_MISSING_LIMIT, JUST_PAST_MISSING_LIMIT**2} <= squared


def test_the_no_source_fill_returns_the_values() -> None:
    assert np.array_equal(_array("fill_rgb_no_source", "output"), _array("fill_rgb_no_source", "inputs", "values"))


if __name__ == "__main__":
    support.run_tests(globals())
