"""cpp/tools/parity/colour_sampling_fixtures.py: trimesh's closest points, the barycentric weights of
colour_sampling.py and the candidate triangles of its k-d tree (parity_data/colour_sampling), checked against the
committed files and against what the cases are meant to show. Needs trimesh."""

import os
import subprocess
import sys
from functools import cache
from pathlib import Path
from typing import Any

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.colour_sampling_fixtures import (
    BARYCENTRIC_FUNCTION,
    CANDIDATES_FUNCTION,
    CLOSEST_POINT_FUNCTION,
    COLOUR_SAMPLING_FOLDER_NAME,
    cases,
    write_colour_sampling_fixtures,
)
from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.stage_encoding import read_fixture_array, read_stage_record
from scipy.spatial import cKDTree

from image_to_bricks.colours import colour_sampling

OTHER_CPU_BLAS_KERNEL = "Nehalem"  # an OpenBLAS kernel every x86-64 CPU runs, whose np.dot adds differently
COMMITTED_FOLDER = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / COLOUR_SAMPLING_FOLDER_NAME


@cache
def _fresh_folder() -> Path:
    return write_colour_sampling_fixtures(Path(support.make_temp_dir("colour_sampling_fresh")))


def _array(name: str, *path: str) -> NDArray[Any]:
    folder = _fresh_folder()
    entry: Any = read_stage_record(folder, name)
    for key in path:
        entry = entry[key]
    return read_fixture_array(folder, entry)


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_FOLDER, _fresh_folder()) == [], (
        "cpp/tests/parity_data/colour_sampling is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = write_colour_sampling_fixtures(Path(support.make_temp_dir("colour_sampling_second")))
    assert describe_stale_fixtures(_fresh_folder(), second) == []


def test_another_openblas_kernel_writes_the_same_bytes() -> None:
    """np.dot's last bit depends on the OpenBLAS kernel of the CPU: the Python reference must not use it."""
    folder = support.make_temp_dir("colour_sampling_other_kernel")
    script = (
        "import sys; from pathlib import Path; sys.path.insert(0, sys.argv[1]);"
        "from parity.colour_sampling_fixtures import write_colour_sampling_fixtures;"
        "write_colour_sampling_fixtures(Path(sys.argv[2]))"
    )
    tools_folder = os.path.join(support.PROJECT_DIR, "cpp", "tools")
    environment = {**os.environ, "OPENBLAS_CORETYPE": OTHER_CPU_BLAS_KERNEL}
    subprocess.run(
        [sys.executable, "-c", script, tools_folder, folder], cwd=support.PROJECT_DIR, env=environment, check=True
    )
    assert describe_stale_fixtures(_fresh_folder(), Path(folder) / COLOUR_SAMPLING_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    assert {case.function for case in cases().values()} == {
        CLOSEST_POINT_FUNCTION,
        BARYCENTRIC_FUNCTION,
        CANDIDATES_FUNCTION,
    }


def test_the_determinant_case_has_triangles_on_both_sides_of_the_degenerate_limit() -> None:
    weights = _array("barycentric_determinant_limit", "output")
    is_degenerate = np.all(weights == [1.0, 0.0, 0.0], axis=1)
    assert is_degenerate.any() and not is_degenerate.all()


def test_the_lattice_has_equal_distances_inside_the_candidates_and_at_the_last_place() -> None:
    """The cases of deviation D3: equal squared distances, where cKDTree's order is the order of its own tree."""
    vertices = _array("candidates_lattice", "inputs", "vertices")
    faces = _array("candidates_lattice", "inputs", "faces")
    points = _array("candidates_lattice", "inputs", "points")
    centres = vertices[faces].mean(axis=1)
    count = colour_sampling.NEAREST_TRIANGLE_CANDIDATES
    distances, _ = cKDTree(centres).query(points, k=count + 1)
    assert (distances[:, : count - 1] == distances[:, 1:count]).any(axis=1).sum() > 0
    assert (distances[:, count - 1] == distances[:, count]).sum() > 0


def test_fewer_triangles_than_candidates_asks_for_all_of_them() -> None:
    faces = _array("candidates_fewer_triangles_than_candidates", "inputs", "faces")
    assert _array("candidates_fewer_triangles_than_candidates", "output").shape[1] == len(faces)


if __name__ == "__main__":
    support.run_tests(globals())
