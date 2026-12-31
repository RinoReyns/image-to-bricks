"""The parity report of one test run: a table of the metric lines that the parity tests print (PLAN.md 4.2.1).

A metric line is one line of the test output, `PARITY|<phase>|<case>|<what>|<metric>|<value>|<tolerance>` (the C++
side is cpp/tests/parity/metric.hpp; docs/cpp_port/ARCHITECTURE.md, "Parity metrics"). ctest keeps the output of every
test in `<build folder>/Testing/Temporary/LastTest.log`. This tool reads that log (or another one) and writes the table
as Markdown to `<build folder>/parity_report.md`, for the gate messages:

    python cpp/tools/parity/report.py cpp/build/linux-gcc
    python cpp/tools/parity/report.py cpp/build/linux-gcc --log saved_ctest_output.txt

With --require, the run must also print every metric of a list (required_metrics.txt: one line `<phase>|<what>|
<metric>|<count>` per kind of metric, with how many lines of it a full desktop run prints), so that a test that is
filtered out or stops before its metric line fails the report instead of giving "all ok". --write-required writes that
list from the log of a full run (after a test was added or removed):

    python cpp/tools/parity/report.py cpp/build/linux-gcc --require cpp/tools/parity/required_metrics.txt
    python cpp/tools/parity/report.py cpp/build/linux-gcc --write-required cpp/tools/parity/required_metrics.txt

Exit code: 0 when every metric is within its tolerance (and every required one was printed), 1 when one is not (or one
is missing), 2 when the log cannot be read, has no metric line or has a malformed one, or the list is malformed.
"""

import argparse
import sys
from collections import Counter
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
REQUIRED_FIELD_COUNT = 4  # phase, what, metric, count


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


type MetricKind = tuple[str, str, str]  # phase, what, metric: the same metric of every case


def metric_kind(metric: Metric) -> MetricKind:
    """The kind of a metric: its phase, what is compared and what is counted (the case left out)."""
    return metric.phase, metric.what, metric.metric


def parse_required_line(line: str) -> tuple[MetricKind, int]:
    """The kind and count of a line of the required list; ReportError when it is malformed."""
    fields = line.rstrip("\r\n").split(FIELD_SEPARATOR)
    if len(fields) != REQUIRED_FIELD_COUNT or not fields[-1].isdigit():
        raise ReportError(f"a required metric line is <phase>|<what>|<metric>|<count>: {line.strip()!r}")
    phase, what, metric, count_text = fields
    return (phase, what, metric), int(count_text)


def read_required_metrics(path: Path) -> dict[MetricKind, int]:
    """The required list: how many lines of each kind a run must print. ReportError when unreadable or malformed."""
    text = read_log(path)
    return dict(parse_required_line(line) for line in text.splitlines() if line.strip())


def required_metrics_text(metrics: Sequence[Metric]) -> str:
    """The required list of a run: one line per kind of metric with its count, sorted."""
    counts = Counter(metric_kind(metric) for metric in metrics)
    return "".join(f"{FIELD_SEPARATOR.join(kind)}{FIELD_SEPARATOR}{counts[kind]}\n" for kind in sorted(counts))


def find_missing_metrics(metrics: Sequence[Metric], required: dict[MetricKind, int]) -> list[str]:
    """A line per kind of metric that the run printed fewer times than required, in the order of the list."""
    counts = Counter(metric_kind(metric) for metric in metrics)
    return [
        f"{' / '.join(kind)}: {counts[kind]} of {count} printed"
        for kind, count in required.items()
        if counts[kind] < count
    ]


def find_metrics(log_text: str) -> list[Metric]:
    """Every metric line of a log, in the order printed."""
    metrics = (parse_metric_line(line) for line in log_text.splitlines())
    return [metric for metric in metrics if metric is not None]


def render_report(metrics: Sequence[Metric], title: str, missing: Sequence[str] = ()) -> str:
    """The report as Markdown: a heading, one table row per metric, a line with the totals and the required metrics
    that the run did not print."""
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
    lines += ["", f"{summary}, {results.count(RESULT_INFO)} info", ""]
    if missing:
        lines += [
            f"Missing metrics ({len(missing)} kinds, {RESULT_OUTSIDE}):",
            "",
            *(f"- {line}" for line in missing),
            "",
        ]
    return "\n".join(lines)


def read_log(log_path: Path) -> str:
    """The text of the log; ReportError when it cannot be read."""
    try:
        return log_path.read_text(encoding="utf-8", errors="replace")
    except OSError as error:
        raise ReportError(
            f"{log_path}: cannot be read ({error.strerror}); run ctest in the build folder first"
        ) from error


def read_metrics(build_folder: Path, log_path: Path | None = None) -> list[Metric]:
    """The metrics of the log of a build folder (or log_path). ReportError when the log is unusable."""
    source = log_path or build_folder / LOG_PATH_IN_BUILD_FOLDER
    metrics = find_metrics(read_log(source))
    if not metrics:
        raise ReportError(f"{source}: no line starts with {METRIC_TAG}{FIELD_SEPARATOR}; did the parity tests run?")
    return metrics


def write_report(build_folder: Path, metrics: Sequence[Metric], missing: Sequence[str] = ()) -> Path:
    """Writes <build folder>/parity_report.md; returns its path."""
    report_path = build_folder / REPORT_FILE_NAME
    report_path.write_text(render_report(metrics, build_folder.name, missing), encoding="utf-8", newline="\n")
    return report_path


def main(argv: Sequence[str] | None = None) -> int:
    """Command line; returns the exit code."""
    parser = argparse.ArgumentParser(description="Collect the parity metric lines of a ctest run into one table.")
    parser.add_argument("build_folder", type=Path, help="the build folder of the preset, e.g. cpp/build/linux-gcc")
    parser.add_argument(
        "--log", type=Path, help="read this log instead of <build folder>/Testing/Temporary/LastTest.log"
    )
    parser.add_argument("--require", type=Path, help="the list of metrics the run must print (required_metrics.txt)")
    parser.add_argument("--write-required", type=Path, help="write the list of metrics of this run to this file")
    arguments = parser.parse_args(argv)
    try:
        metrics = read_metrics(arguments.build_folder, arguments.log)
        required = read_required_metrics(arguments.require) if arguments.require else {}
    except ReportError as error:
        print(f"parity report: {error}", file=sys.stderr)
        return EXIT_UNUSABLE_LOG
    if arguments.write_required:
        arguments.write_required.write_text(required_metrics_text(metrics), encoding="utf-8", newline="\n")
    missing = find_missing_metrics(metrics, required)
    report_path = write_report(arguments.build_folder, metrics, missing)
    outside = [metric for metric in metrics if metric.result == RESULT_OUTSIDE]
    print(
        f"wrote {report_path}: {len(metrics)} metrics, {len(outside)} outside their tolerance, {len(missing)} missing"
    )
    return EXIT_OUTSIDE_TOLERANCE if outside or missing else EXIT_WITHIN_TOLERANCE


if __name__ == "__main__":
    sys.exit(main())
