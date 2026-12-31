"""Time Python and the C++ program itb on the golden cases and measure their peak memory (P8.3, docs/cpp_port/PLAN.md).

Each case (robot, frog, bear, and the bear at 16 studs for the mobile memory budget) is built `--runs` times by
model_to_bricks.py and by itb, the two sides taking turns, each run into its own folder with the arguments of
build_cases.py. Times are wall clock with process start; the result per side is the median time and the highest peak
resident memory of its runs. Both are for information only (PLAN.md 4.2.1: speed-up target >= 5x on the bear, mobile
budget <= 500 MB for a 16-stud build): the tool prints a table and the metric lines
`PARITY|P8|<case>|<what>|<metric>|<value>|info` that report.py --log collects, and fails only when a build fails.

    python cpp/tools/parity/benchmark.py --itb cpp/build/linux-gcc/apps/itb/itb --workdir p8_benchmark_1

Exit code 0 when every build ran, 2 when one failed (its folder's run_log.txt says why).
"""

import argparse
import statistics
import sys
from collections.abc import Sequence
from dataclasses import dataclass, replace
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tests"))  # support, used by the build cases

from parity.build_cases import PROJECT_DIR, BuildCase, BuildRun, cpp_run, golden_build_cases, python_run
from parity.process_measure import ProcessMeasurement, run_measured

DEFAULT_RUN_COUNT = 5
TIMED_GOLDEN_CASES = ("robot", "frog", "bear")
MOBILE_SOURCE_CASE = "bear"
MOBILE_TARGET_STUDS = 16  # PLAN.md 4.2.1: the mobile memory budget is for a 16-stud build
MOBILE_CASE_NAME = f"{MOBILE_SOURCE_CASE}_{MOBILE_TARGET_STUDS}_studs"
TARGET_STUDS_OPTION = "--target-studs"
SPEED_UP_TARGET = 5.0  # C++ against Python on the bear, a target to report, not a gate
MOBILE_MEMORY_BUDGET_MB = 500.0  # C++ peak resident memory of a 16-stud build, a budget to report, not a gate
METRIC_PHASE = "P8"
INFO_TOLERANCE = "info"
EXIT_ALL_RAN = 0
EXIT_BUILD_FAILED = 2
RUN_FOLDER_PREFIX = "run_"


@dataclass(frozen=True)
class SideResult:
    """The runs of one side (Python or C++) on one case: median wall-clock seconds and highest peak memory in MB."""

    median_seconds: float
    peak_memory_megabytes: float


@dataclass(frozen=True)
class CaseResult:
    """The benchmark of one case: both sides."""

    case_name: str
    python: SideResult
    cpp: SideResult

    @property
    def speed_up(self) -> float:
        """How many times faster itb is than model_to_bricks.py (median against median)."""
        return self.python.median_seconds / self.cpp.median_seconds


class BuildFailedError(Exception):
    """A timed build ended with a non-zero exit code."""


def with_target_studs(case: BuildCase, name: str, target_studs: int) -> BuildCase:
    """The case under another name with --target-studs set to target_studs (added when the case has none)."""
    arguments = list(case.arguments)
    if TARGET_STUDS_OPTION in arguments:
        arguments[arguments.index(TARGET_STUDS_OPTION) + 1] = str(target_studs)
    else:
        arguments += [TARGET_STUDS_OPTION, str(target_studs)]
    return replace(case, name=name, arguments=tuple(arguments))


def benchmark_cases(golden_cases: Sequence[BuildCase]) -> list[BuildCase]:
    """The timed golden cases in TIMED_GOLDEN_CASES order, then the 16-stud copy of the mobile source case."""
    case_by_name = {case.name: case for case in golden_cases}
    timed = [case_by_name[name] for name in TIMED_GOLDEN_CASES]
    return [*timed, with_target_studs(case_by_name[MOBILE_SOURCE_CASE], MOBILE_CASE_NAME, MOBILE_TARGET_STUDS)]


def side_result(measurements: Sequence[ProcessMeasurement]) -> SideResult:
    """The median time and the highest peak memory of a side's runs."""
    return SideResult(
        statistics.median(measurement.seconds for measurement in measurements),
        max(measurement.peak_memory_megabytes for measurement in measurements),
    )


def run_checked(run: BuildRun) -> ProcessMeasurement:
    """Runs one build from the project folder and measures it; BuildFailedError when it fails."""
    measurement = run_measured(run.command, PROJECT_DIR)
    if measurement.exit_code != 0:
        raise BuildFailedError(f"{run.outdir}: the build ended with exit code {measurement.exit_code}")
    return measurement


def benchmark_case(case: BuildCase, itb_program: Path, workdir: Path, run_count: int) -> CaseResult:
    """Builds the case run_count times with each side, taking turns, into <workdir>/run_<n>/<case>/<side>."""
    python_measurements: list[ProcessMeasurement] = []
    cpp_measurements: list[ProcessMeasurement] = []
    for run_number in range(1, run_count + 1):
        run_dir = workdir / f"{RUN_FOLDER_PREFIX}{run_number}"
        python_measurements.append(run_checked(python_run(case, run_dir)))
        cpp_measurements.append(run_checked(cpp_run(itb_program, case, run_dir)))
    return CaseResult(case.name, side_result(python_measurements), side_result(cpp_measurements))


def metric_line(case_name: str, what: str, metric: str, value: float) -> str:
    """An info-only metric line for report.py."""
    return f"PARITY|{METRIC_PHASE}|{case_name}|{what}|{metric}|{value:.2f}|{INFO_TOLERANCE}"


def metric_lines(result: CaseResult, run_count: int) -> list[str]:
    """The metric lines of a case: speed-up, both median times and both peak memories."""
    runs = f"median of {run_count} runs"
    return [
        metric_line(result.case_name, "speed", f"C++ speed-up ({runs})", result.speed_up),
        metric_line(result.case_name, "speed", f"Python seconds ({runs})", result.python.median_seconds),
        metric_line(result.case_name, "speed", f"C++ seconds ({runs})", result.cpp.median_seconds),
        metric_line(result.case_name, "memory", "Python peak MB", result.python.peak_memory_megabytes),
        metric_line(result.case_name, "memory", "C++ peak MB", result.cpp.peak_memory_megabytes),
    ]


def results_table(results: Sequence[CaseResult]) -> str:
    """A Markdown table of the results, with the target and the budget in the header."""
    header = [
        f"| Case | Python s | C++ s | Speed-up (target >= {SPEED_UP_TARGET:g}x on bear) | Python MB "
        f"| C++ MB (mobile budget <= {MOBILE_MEMORY_BUDGET_MB:g} MB at {MOBILE_TARGET_STUDS} studs) |",
        "|---|---|---|---|---|---|",
    ]
    rows = [
        f"| {result.case_name} | {result.python.median_seconds:.2f} | {result.cpp.median_seconds:.2f} "
        f"| {result.speed_up:.1f}x | {result.python.peak_memory_megabytes:.0f} "
        f"| {result.cpp.peak_memory_megabytes:.0f} |"
        for result in results
    ]
    return "\n".join(header + rows)


def positive_whole_number(text: str) -> int:
    """argparse type: a whole number >= 1."""
    value = int(text)
    if value < 1:
        raise argparse.ArgumentTypeError(f"must be at least 1, got {value}")
    return value


def parse_arguments(arguments: Sequence[str]) -> argparse.Namespace:
    """The command line: --itb, a new --workdir, --runs and --only."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--itb", type=Path, required=True, help="the C++ program")
    parser.add_argument("--workdir", type=Path, required=True, help="a new folder for the builds")
    parser.add_argument("--runs", type=positive_whole_number, default=DEFAULT_RUN_COUNT, help="runs per case and side")
    parser.add_argument("--only", action="append", default=[], help="time only this case (repeatable)")
    options = parser.parse_args(arguments)
    if options.workdir.exists():
        parser.error(f"--workdir must be a folder that does not exist yet: {options.workdir}")
    known_names = {case.name for case in benchmark_cases(golden_build_cases())}
    unknown_names = sorted(set(options.only) - known_names)
    if unknown_names:
        parser.error(f"--only: unknown case {', '.join(unknown_names)}; known: {', '.join(sorted(known_names))}")
    return options


def main(arguments: Sequence[str]) -> int:
    """The command line; returns the exit code."""
    options = parse_arguments(arguments)
    cases = [case for case in benchmark_cases(golden_build_cases()) if not options.only or case.name in options.only]
    results: list[CaseResult] = []
    try:
        for case in cases:
            result = benchmark_case(case, options.itb.resolve(), options.workdir.resolve(), options.runs)
            print("\n".join(metric_lines(result, options.runs)), flush=True)
            results.append(result)
    except BuildFailedError as error:
        print(error)
        return EXIT_BUILD_FAILED
    print(results_table(results))
    return EXIT_ALL_RAN


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
