"""The parity report of one test run: a table of the metric lines that the parity tests print (PLAN.md 4.2.1).

A metric line is one line of the test output, `PARITY|<phase>|<case>|<what>|<metric>|<value>|<tolerance>` (the C++
side is cpp/tests/parity/metric.hpp; docs/cpp_port/ARCHITECTURE.md, "Parity metrics"). ctest keeps the output of every
test in `<build folder>/Testing/Temporary/LastTest.log`. This tool reads that log (or another one) and writes the table
as Markdown to `<build folder>/parity_report.md`, for the gate messages:

    python cpp/tools/parity/report.py cpp/build/linux-gcc
    python cpp/tools/parity/report.py cpp/build/linux-gcc --log saved_ctest_output.txt

Exit code: 0 when every metric is within its tolerance, 1 when one is not, 2 when the log cannot be read, has no
metric line or has a malformed one.
"""

import argparse
import sys
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path

METRIC_TAG = "PARITY"
FIELD_SEPARATOR = "|"
INFO_TOLERANCE = "info"
METRIC_FIELD_COUNT = 7  # the tag and six fields
LOG_PATH_IN_BUILD_FOLDER = Path("Testing") / "Temporary" / "LastTest.log"
REPORT_FILE_NAME = "parity_report.md"
RESULT_WITHIN = "ok"
RESULT_OUTSIDE = "FAIL"
RESULT_INFO = "info"
EXIT_WITHIN_TOLERANCE = 0
EXIT_OUTSIDE_TOLERANCE = 1
EXIT_UNUSABLE_LOG = 2


class ReportError(Exception):
    """The log cannot be turned into a report (unreadable, no metric lines, a malformed line)."""


@dataclass(frozen=True)
class Metric:
    """One metric line."""

    phase: str
    case_name: str
    what: str
    metric: str
    value: float
    tolerance: float | None  # None = for information only

    @property
    def result(self) -> str:
        """RESULT_WITHIN or RESULT_OUTSIDE (the value is at most the tolerance or not); RESULT_INFO without one."""
        if self.tolerance is None:
            return RESULT_INFO
        return RESULT_WITHIN if self.value <= self.tolerance else RESULT_OUTSIDE


def parse_metric_line(line: str) -> Metric | None:
    """The metric of a line, None when the line is not a metric line (it does not start with the tag).
    ReportError when it starts with the tag but is malformed."""
    fields = line.rstrip("\r\n").split(FIELD_SEPARATOR)
    if fields[0] != METRIC_TAG:
        return None
    if len(fields) != METRIC_FIELD_COUNT:
        raise ReportError(f"a metric line needs {METRIC_FIELD_COUNT - 1} fields after {METRIC_TAG}: {line.strip()!r}")
    _, phase, case_name, what, metric, value_text, tolerance_text = fields
    try:
        value = float(value_text)
        tolerance = None if tolerance_text == INFO_TOLERANCE else float(tolerance_text)
    except ValueError as error:
        raise ReportError(
            f"the value and the tolerance must be numbers (or {INFO_TOLERANCE}): {line.strip()!r}"
        ) from error
    return Metric(phase, case_name, what, metric, value, tolerance)


def find_metrics(log_text: str) -> list[Metric]:
    """Every metric line of a log, in the order printed."""
    metrics = (parse_metric_line(line) for line in log_text.splitlines())
    return [metric for metric in metrics if metric is not None]


def render_report(metrics: Sequence[Metric], title: str) -> str:
    """The report as Markdown: a heading, one table row per metric and a line with the totals."""
    lines = [
        f"# Parity report: {title}",
        "",
        "| Phase | Case | What | Metric | Value | Tolerance | Result |",
        "|---|---|---|---|---|---|---|",
    ]
    for metric in metrics:
        tolerance_text = INFO_TOLERANCE if metric.tolerance is None else f"{metric.tolerance:g}"
        cells = (metric.phase, metric.case_name, metric.what, metric.metric, f"{metric.value:g}", tolerance_text)
        lines.append("| " + " | ".join((*cells, metric.result)) + " |")
    results = [metric.result for metric in metrics]
    summary = f"{len(metrics)} metrics: {results.count(RESULT_WITHIN)} ok, {results.count(RESULT_OUTSIDE)} FAIL"
    return "\n".join([*lines, "", f"{summary}, {results.count(RESULT_INFO)} info", ""])


def read_log(log_path: Path) -> str:
    """The text of the log; ReportError when it cannot be read."""
    try:
        return log_path.read_text(encoding="utf-8", errors="replace")
    except OSError as error:
        raise ReportError(
            f"{log_path}: cannot be read ({error.strerror}); run ctest in the build folder first"
        ) from error


def write_report(build_folder: Path, log_path: Path | None = None) -> tuple[Path, list[Metric]]:
    """Read the log of a build folder (or log_path), write <build folder>/parity_report.md; returns its path and the
    metrics. ReportError when the log is unusable."""
    source = log_path or build_folder / LOG_PATH_IN_BUILD_FOLDER
    metrics = find_metrics(read_log(source))
    if not metrics:
        raise ReportError(f"{source}: no line starts with {METRIC_TAG}{FIELD_SEPARATOR}; did the parity tests run?")
    report_path = build_folder / REPORT_FILE_NAME
    report_path.write_text(render_report(metrics, build_folder.name), encoding="utf-8", newline="\n")
    return report_path, metrics


def main(argv: Sequence[str] | None = None) -> int:
    """Command line; returns the exit code."""
    parser = argparse.ArgumentParser(description="Collect the parity metric lines of a ctest run into one table.")
    parser.add_argument("build_folder", type=Path, help="the build folder of the preset, e.g. cpp/build/linux-gcc")
    parser.add_argument(
        "--log", type=Path, help="read this log instead of <build folder>/Testing/Temporary/LastTest.log"
    )
    arguments = parser.parse_args(argv)
    try:
        report_path, metrics = write_report(arguments.build_folder, arguments.log)
    except ReportError as error:
        print(f"parity report: {error}", file=sys.stderr)
        return EXIT_UNUSABLE_LOG
    outside = [metric for metric in metrics if metric.result == RESULT_OUTSIDE]
    print(f"wrote {report_path}: {len(metrics)} metrics, {len(outside)} outside their tolerance")
    return EXIT_OUTSIDE_TOLERANCE if outside else EXIT_WITHIN_TOLERANCE


if __name__ == "__main__":
    sys.exit(main())
