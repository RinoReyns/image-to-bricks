"""cpp/tools/parity/voxel_fixtures.py: what trimesh gives for voxelising the synthetic meshes (parity_data/voxels),
checked against the committed files and against what the cases are meant to show. Needs trimesh."""

import json
import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.stage_encoding import MAX_FIXTURE_FILE_BYTES
from parity.voxel_fixtures import VOXELS_FOLDER_NAME, _cases, write_voxel_fixtures

COMMITTED_VOXELS = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / VOXELS_FOLDER_NAME
REFUSED_CASES = {"eleven_rounds"}
UNCUT_CASES = {"short_edges", "edge_exactly_half_pitch", "half_cells_round_to_even"}


def _write_fresh(prefix: str) -> Path:
    return write_voxel_fixtures(Path(support.make_temp_dir(prefix)))


def _output_of(folder: Path, name: str) -> dict[str, object]:
    output: dict[str, object] = json.loads((folder / f"{name}.json").read_text())["output"]
    return output


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_VOXELS, _write_fresh("voxels_fresh")) == [], (
        "cpp/tests/parity_data/voxels is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    assert describe_stale_fixtures(_write_fresh("voxels_first"), _write_fresh("voxels_second")) == []


def test_every_case_has_a_stage_file_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _write_fresh("voxels_files")
    for name in _cases():
        assert b"\r" not in (folder / f"{name}.json").read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_only_the_case_past_the_round_limit_is_refused() -> None:
    folder = _write_fresh("voxels_refused")
    refused = {name for name in _cases() if "error" in _output_of(folder, name)}
    assert refused == REFUSED_CASES


def test_the_uncut_cases_keep_their_triangles_and_the_others_are_cut() -> None:
    folder = _write_fresh("voxels_cut")
    for name, case in _cases().items():
        output = _output_of(folder, name)
        if name in REFUSED_CASES:
            continue
        is_uncut = output["subdivided_triangle_count"] == len(case.faces)
        assert is_uncut == (name in UNCUT_CASES), name


def test_the_two_windings_of_the_two_cut_triangle_take_different_diagonals() -> None:
    folder = _write_fresh("voxels_diagonals")
    along_a_q = (folder / "two_long_sides_cut_a_q.output.subdivided_triangles.bin").read_bytes()
    along_p_c = (folder / "two_long_sides_cut_p_c.output.subdivided_triangles.bin").read_bytes()
    assert along_a_q != along_p_c


if __name__ == "__main__":
    support.run_tests(globals())
