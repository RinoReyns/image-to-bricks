"""The P8.3 benchmark (cpp/tools/parity/benchmark.py): the timed cases, the median and peak, the metric lines and the
memory measurement of a small child process (no build is run here).

    python tests/test_cpp_benchmark.py
"""

import contextlib
import io
import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.benchmark import (
    MOBILE_CASE_NAME,
    TARGET_STUDS_OPTION,
    CaseResult,
    SideResult,
    benchmark_cases,
    main,
    metric_lines,
    results_table,
    side_result,
    with_target_studs,
)
from parity.build_cases import BuildCase
from parity.process_measure import BYTES_PER_MEGABYTE, ProcessMeasurement, run_measured
from parity.report import parse_metric_line

ARGPARSE_USAGE_ERROR = 2  # argparse's exit code for a refused command line
ALLOCATED_MEGABYTES = 200  # what the measured child process holds at its peak
EXIT_CODE_OF_CHILD = 3


def golden_case(name: str) -> BuildCase:
    return BuildCase(name, (f"{name}.glb", TARGET_STUDS_OPTION, "12", "--pdf"))


def test_target_studs_are_replaced_or_added() -> None:
    replaced = with_target_studs(golden_case("bear"), "bear_16", 16)
    added = with_target_studs(BuildCase("cube", ("cube.glb",)), "cube_16", 16)
    assert replaced == BuildCase("bear_16", ("bear.glb", TARGET_STUDS_OPTION, "16", "--pdf"))
    assert added == BuildCase("cube_16", ("cube.glb", TARGET_STUDS_OPTION, "16"))


def test_robot_frog_bear_and_the_16_stud_bear_are_timed() -> None:
    cases = benchmark_cases([golden_case(name) for name in ("textured_robot", "bear", "frog", "robot")])
    assert [case.name for case in cases] == ["robot", "frog", "bear", MOBILE_CASE_NAME]
    assert cases[-1].arguments[1:3] == (TARGET_STUDS_OPTION, "16")


def test_a_side_takes_the_median_time_and_the_highest_peak() -> None:
    measurements = [ProcessMeasurement(0, seconds, int(seconds) * BYTES_PER_MEGABYTE) for seconds in (3.0, 9.0, 1.0)]
    assert side_result(measurements) == SideResult(3.0, 9.0)


def test_metric_lines_are_info_only_report_lines() -> None:
    result = CaseResult("bear", SideResult(6.0, 300.0), SideResult(2.0, 100.0))
    metrics = [parse_metric_line(line) for line in metric_lines(result, 5)]
    assert all(metric is not None and metric.tolerance is None and metric.phase == "P8" for metric in metrics)
    assert [metric.value for metric in metrics if metric is not None] == [3.0, 6.0, 2.0, 300.0, 100.0]


def test_the_table_has_a_row_per_case() -> None:
    table = results_table([CaseResult("bear", SideResult(6.0, 300.0), SideResult(2.0, 100.0))])
    assert table.splitlines()[-1] == "| bear | 6.00 | 2.00 | 3.0x | 300 | 100 |"


def test_the_peak_memory_and_exit_code_of_a_child_are_measured() -> None:
    # Written bytes, not bytearray(n): resident memory counts only the pages that were touched.
    allocate = f"import sys; held = b'x' * ({ALLOCATED_MEGABYTES} * 1024 * 1024); sys.exit({EXIT_CODE_OF_CHILD})"
    measurement = run_measured([sys.executable, "-c", allocate], Path(support.PROJECT_DIR))
    assert measurement.exit_code == EXIT_CODE_OF_CHILD
    assert measurement.peak_memory_megabytes >= ALLOCATED_MEGABYTES
    assert measurement.seconds > 0


def test_the_command_line_needs_a_new_workdir_and_known_cases() -> None:
    existing = support.make_temp_dir("benchmark_workdir")
    new_folder = os.path.join(existing, "new")
    refused = (
        ["--itb", "itb", "--workdir", existing],
        ["--itb", "itb", "--workdir", new_folder, "--only", "dragon"],
        ["--itb", "itb", "--workdir", new_folder, "--runs", "0"],
        ["--workdir", new_folder],
    )
    with support.quiet_stdout(), contextlib.redirect_stderr(io.StringIO()):
        for arguments in refused:
            try:
                main(arguments)
            except SystemExit as error:
                assert error.code == ARGPARSE_USAGE_ERROR, arguments
            else:
                raise AssertionError(f"{arguments} should be refused")


if __name__ == "__main__":
    support.run_tests(globals())
