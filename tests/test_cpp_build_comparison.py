"""The P8.2 comparison of a Python build and an itb build (cpp/tools/parity/compare_builds.py --itb): the cases it
builds, the log exceptions and the file comparisons, on small texts and folders (no build is run here).

    python tests/test_cpp_build_comparison.py
"""

import contextlib
import io
import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.build_cases import (
    CPP_MODEL_OPTION,
    OUTDIR_OPTION,
    PYTHON_MODEL_OPTION,
    BuildCase,
    all_build_cases,
    cpp_run,
    python_run,
    without_outdir,
)
from parity.build_outputs import compare_csv_files, compare_picture_files
from parity.compare_builds import main
from parity.log_compare import compare_logs, differing_log_lines, normalised_log_lines

OUTDIR = Path("/builds/robot/python")
ARGPARSE_USAGE_ERROR = 2  # argparse's exit code for a refused command line
CASE = BuildCase("robot", ("robot.glb", "--target-studs", "12"))


def test_without_outdir_drops_the_option_and_its_folder() -> None:
    assert without_outdir(["a.glb", "--outdir", "x", "--pdf"]) == ["a.glb", "--pdf"]


def test_every_golden_case_and_option_set_is_built_once() -> None:
    cases = all_build_cases(Path(support.make_temp_dir("build_cases")))
    names = [case.name for case in cases]
    assert len(names) == len(set(names)), names
    assert {"robot", "frog", "bear", "textured_robot", "switches_off", "hand_built_base"} <= set(names), names
    assert all(OUTDIR_OPTION not in case.arguments for case in cases)


def test_python_saves_its_model_once_and_itb_its_model_file() -> None:
    python_command = python_run(CASE, Path("/work")).command
    assert python_command.count(PYTHON_MODEL_OPTION) == 1
    saved_already = BuildCase("robot", (*CASE.arguments, PYTHON_MODEL_OPTION))
    assert python_run(saved_already, Path("/work")).command.count(PYTHON_MODEL_OPTION) == 1
    cpp = cpp_run(Path("itb"), CASE, Path("/work"))
    assert CPP_MODEL_OPTION in cpp.command
    assert cpp.outdir == Path("/work/robot/cpp")


def test_the_listed_exceptions_leave_the_log() -> None:
    log = "\n".join(
        [
            "python model_to_bricks.py robot.glb",
            "Sampling texture on 10 exposed voxel faces...",
            "\rColouring voxels:   0%|  | 0/1\rColouring voxels: 100%|##| 1/1",
            f"  saved colour debug: {OUTDIR}/robot_dbg1_raw_rgb.png",
            "  ... re-tiling around weak joints: done in 12 s (so far 1 ties, 0 grown, 2 re-tilings)",
            "Brick placement verification:",
            "  missing cells: 0",
            f"{OUTDIR}/robot_model.pkl",
            f"  -> {OUTDIR}/robot_inventory.csv",
        ]
    )
    assert normalised_log_lines(log, OUTDIR) == [
        "Sampling texture on 10 exposed voxel faces...",
        "  ... re-tiling around weak joints: done in N s (so far 1 ties, 0 grown, 2 re-tilings)",
        "{outdir}/robot_model.<file>",
        "  -> {outdir}/robot_inventory.csv",
    ]


def test_a_missing_or_changed_line_is_a_difference() -> None:
    assert differing_log_lines(["a", "b", "c"], ["a", "b", "c"]) == []
    assert differing_log_lines(["a", "b", "c"], ["a", "c", "d"]) == ["- b", "+ d"]


def test_a_missing_log_is_a_difference() -> None:
    folder = Path(support.make_temp_dir("log_compare"))
    assert compare_logs(folder / "python", folder / "cpp") == [f"log: {folder / 'python' / 'run_log.txt'} is missing"]


def write_files(folder: Path, files: dict[str, bytes]) -> None:
    """Writes files (relative path -> bytes) into folder."""
    for relative_path, content in files.items():
        path = folder / relative_path
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)


def test_csv_files_are_compared_byte_for_byte() -> None:
    folder = Path(support.make_temp_dir("csv_compare"))
    write_files(folder / "python", {"a.csv": b"x\r\n", "b.csv": b"y\r\n", "only.csv": b""})
    write_files(folder / "cpp", {"a.csv": b"x\r\n", "b.csv": b"y\n"})
    assert compare_csv_files(folder / "python", folder / "cpp") == [
        "CSV only.csv: only Python wrote it",
        "CSV b.csv: the bytes differ",
    ]


def test_only_the_ported_pictures_must_be_on_both_sides() -> None:
    folder = Path(support.make_temp_dir("picture_compare"))
    write_files(folder / "python", {"layers/layer_01.png": b"", "robot_view_front.png": b"", "robot_dbg1.png": b""})
    write_files(folder / "cpp", {"layers/layer_01.png": b"", "layers/extra.png": b""})
    assert compare_picture_files(folder / "python", folder / "cpp") == [
        "picture robot_view_front.png: only Python wrote it",
        "picture layers/extra.png: only C++ wrote it",
    ]


def test_the_command_line_needs_a_new_workdir_with_itb() -> None:
    existing = support.make_temp_dir("compare_builds_workdir")
    with support.quiet_stdout(), contextlib.redirect_stderr(io.StringIO()):
        for arguments in (["--itb", "itb"], ["--itb", "itb", "--workdir", existing], []):
            try:
                main(arguments)
            except SystemExit as error:
                assert error.code == ARGPARSE_USAGE_ERROR, arguments
            else:
                raise AssertionError(f"{arguments} should be refused")


if __name__ == "__main__":
    support.run_tests(globals())
