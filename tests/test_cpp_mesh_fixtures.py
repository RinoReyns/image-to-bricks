"""cpp/tools/parity/mesh_fixtures.py: the synthetic GLB files of the C++ loader (parity_data/mesh) and what trimesh
returns for them, checked against the committed files and against what the cases are meant to show. Needs trimesh."""

import os
import sys
from pathlib import Path
from typing import Any

import numpy as np
import numpy.typing as npt
import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME
from parity.mesh_fixtures import (
    GLB_MAGIC,
    MESH_FOLDER_NAME,
    TEXTURE_SIZE,
    _cases,
    _grid_mesh,
    _grid_uv,
    write_mesh_fixtures,
)
from parity.stage_encoding import read_fixture_array, read_stage_record

COMMITTED_PARITY_DATA = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"


def _write_fresh(prefix: str) -> Path:
    return write_mesh_fixtures(Path(support.make_temp_dir(prefix)))


def _output(folder: Path, case: str, name: str) -> npt.NDArray[Any]:
    entry = read_stage_record(folder, case)["output"][name]
    return read_fixture_array(folder, entry)


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    fresh = _write_fresh("mesh_fresh")
    committed = COMMITTED_PARITY_DATA / MESH_FOLDER_NAME
    assert describe_stale_fixtures(committed, fresh) == [], (
        "cpp/tests/parity_data/mesh is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    assert describe_stale_fixtures(_write_fresh("mesh_first"), _write_fresh("mesh_second")) == []


def test_every_case_has_a_glb_and_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _write_fresh("mesh_files")
    for case in _cases():
        assert (folder / f"{case}.glb").read_bytes().startswith(GLB_MAGIC)
        record = read_stage_record(folder, case)
        assert list(record) == ["function", "inputs", "inputs_after", "output"]
        assert record["inputs"] == {"glb_path": f"{case}.glb"}
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_a_node_the_scene_does_not_reach_is_ignored() -> None:
    folder = _write_fresh("mesh_outside")
    assert (
        _output(folder, "node_outside_scene", "vertices").tobytes()
        == _output(folder, "colours_rgb", "vertices").tobytes()
    )
    assert _output(folder, "node_outside_scene", "vertices").tobytes() == _grid_mesh()[0].astype(np.float64).tobytes()


def test_the_exact_transform_is_scale_then_translation_of_the_grid() -> None:
    folder = _write_fresh("mesh_exact")
    expected = _grid_mesh()[0].astype(np.float64) * [2, 0.5, 4] + [0.5, -0.25, 2]
    assert _output(folder, "trs_exact", "vertices").tobytes() == expected.tobytes()


def test_a_mirror_reverses_the_winding_and_other_transforms_do_not() -> None:
    folder = _write_fresh("mesh_mirror")
    triangles = _grid_mesh()[1].astype(np.int64)
    assert _output(folder, "mirror_x", "faces").tobytes() == np.fliplr(triangles).tobytes()
    for case in ("matrix_blender", "trs_decimal", "parent_child"):
        assert _output(folder, case, "faces").tobytes() == triangles.tobytes()


def test_the_decimal_transform_is_not_exact_in_float32() -> None:
    """The case exists to separate float64 from float32: rounding the result to float32 must change it."""
    folder = _write_fresh("mesh_decimal")
    vertices = _output(folder, "trs_decimal", "vertices")
    assert vertices.tobytes() != vertices.astype(np.float32).astype(np.float64).tobytes()


def test_vertex_colours_are_recorded_as_rgba_for_rgb_and_rgba_files() -> None:
    folder = _write_fresh("mesh_colours")
    rgb, rgba = (_output(folder, case, "vertex_colours") for case in ("colours_rgb", "colours_rgba"))
    assert rgb.shape == rgba.shape == (30, 4)
    assert set(rgb[:, 3]) == {255}


def test_the_texture_case_records_the_flipped_uv_the_texture_and_the_rounded_factor() -> None:
    folder = _write_fresh("mesh_texture")
    record = read_stage_record(folder, "texture")["output"]
    assert record["vertex_colours"] is None
    expected_uv = _grid_uv().astype(np.float64)
    expected_uv[:, 1] = (1.0 - _grid_uv()[:, 1]).astype(np.float64)
    assert _output(folder, "texture", "texture_coordinates").tobytes() == expected_uv.tobytes()
    material = record["material"]
    assert read_fixture_array(folder, material["base_colour_texture"]).shape == (TEXTURE_SIZE, TEXTURE_SIZE, 3)
    assert read_fixture_array(folder, material["base_colour_factor"]).tolist() == [128, 255, 0, 51]


if __name__ == "__main__":
    support.run_tests(globals())
