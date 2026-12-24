"""cpp/tools/parity/mesh_edit_fixtures.py: what trimesh gives for rotating and scaling the GLB cases
(parity_data/mesh_edits) and the rotation matrices with numpy's sines and cosines (parity_data/mesh_rotation),
checked against the committed files and against what the cases are meant to show. Needs trimesh."""

import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.mesh_edit_fixtures import (
    MESH_EDITS_FOLDER_NAME,
    MESH_ROTATION_FOLDER_NAME,
    TRIG_CASE_PREFIX,
    _cases,
    write_mesh_edit_fixtures,
    write_rotation_matrix_fixture,
)
from parity.mesh_fixtures import write_mesh_fixtures
from parity.stage_encoding import read_stage_record

PROJECT_PATH = Path(support.PROJECT_DIR)
COMMITTED_PARITY_DATA = PROJECT_PATH / "cpp" / "tests" / "parity_data"
PUBLIC_FIXTURES = PROJECT_PATH / "tests" / "fixtures" / "public"


def _write_fresh(prefix: str) -> Path:
    parity_data = Path(support.make_temp_dir(prefix))
    write_mesh_fixtures(parity_data)
    write_mesh_edit_fixtures(parity_data, PUBLIC_FIXTURES)
    write_rotation_matrix_fixture(parity_data)
    return parity_data


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    fresh = _write_fresh("mesh_edits_fresh")
    for folder_name in (MESH_EDITS_FOLDER_NAME, MESH_ROTATION_FOLDER_NAME):
        assert describe_stale_fixtures(COMMITTED_PARITY_DATA / folder_name, fresh / folder_name) == [], (
            f"cpp/tests/parity_data/{folder_name} is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
        )


def test_two_runs_write_the_same_bytes() -> None:
    first = _write_fresh("mesh_edits_first")
    second = _write_fresh("mesh_edits_second")
    for folder_name in (MESH_EDITS_FOLDER_NAME, MESH_ROTATION_FOLDER_NAME):
        assert describe_stale_fixtures(first / folder_name, second / folder_name) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _write_fresh("mesh_edits_files") / MESH_EDITS_FOLDER_NAME
    assert read_pack(folder).case_names == sorted(_cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_only_the_cases_with_trig_in_their_name_use_angles_that_are_not_right_angles() -> None:
    for name, case in _cases().items():
        angles = case.rotation_degrees or (0.0, 0.0, 0.0)
        only_right_angles = all(angle % 90.0 == 0.0 for angle in angles)
        assert name.startswith(TRIG_CASE_PREFIX) != only_right_angles, name


def test_the_rotation_matrix_fixture_is_written() -> None:
    folder = _write_fresh("mesh_rotation") / MESH_ROTATION_FOLDER_NAME
    record = read_stage_record(folder, "rotation_matrices")
    assert len(record["output"]) > 0


if __name__ == "__main__":
    support.run_tests(globals())
