"""The C interface through Python's ctypes (cpp/tools/itb_capi.py): a build with options, and the refusals. Skipped when
the shared library is not built (cmake --build cpp/build/<preset>); ITB_CAPI_BUILD_DIR names another build folder.

    python tests/test_cpp_capi.py
"""

import ctypes
import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from itb_capi import CApiError, build, find_library, load_library

BUILD_FOLDER_VARIABLE = "ITB_CAPI_BUILD_DIR"
ROBOT_GLB = Path(support.PUBLIC_FIXTURES_DIR) / "robot.glb"
SMALL_BUILD_OPTIONS = {"target-studs": 8, "no-views": True, "no-log": True}


def built_library() -> ctypes.CDLL:
    build_folder = Path(os.environ.get(BUILD_FOLDER_VARIABLE, Path(support.PROJECT_DIR) / "cpp" / "build"))
    path = find_library(build_folder)
    if path is None:
        raise support.SkipTest(f"{build_folder}: the shared library itb_capi is not built")
    return load_library(path)


def test_a_build_reports_pieces_layers_and_files() -> None:
    outdir = Path(support.make_temp_dir("capi_build")) / "out"
    report = build(built_library(), ROBOT_GLB, SMALL_BUILD_OPTIONS, outdir)
    assert report["pieces"] > 0
    assert report["layers"] > 0
    assert "robot_inventory.csv" in report["files"]
    assert (outdir / "robot_inventory.csv").is_file()


def test_a_wrong_option_raises_with_the_message_of_the_command_line() -> None:
    outdir = Path(support.make_temp_dir("capi_refused")) / "out"
    try:
        build(built_library(), ROBOT_GLB, {"base-shape": "square"}, outdir)
    except CApiError as error:
        assert "invalid choice: 'square'" in str(error)
    else:
        raise AssertionError("the wrong option should be refused")


if __name__ == "__main__":
    support.run_tests(globals())
