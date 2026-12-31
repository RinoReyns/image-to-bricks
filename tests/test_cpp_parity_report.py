"""cpp/tools/parity/report.py: the metric lines of the parity tests become one table (no mesh library needed)."""

import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.report import (
    EXIT_OUTSIDE_TOLERANCE,
    EXIT_UNUSABLE_LOG,
    EXIT_WITHIN_TOLERANCE,
    LOG_PATH_IN_BUILD_FOLDER,
    REPORT_FILE_NAME,
    Metric,
    ReportError,
    find_metrics,
    main,
    parse_metric_line,
    read_required_metrics,
    render_report,
)

# The line that cpp/tests/parity/metric_test.cpp expects from format_metric_line for the same metric.
SAMPLE_LINE = "PARITY|P2 options|robot|options of build_model|values differing|0|0"
SAMPLE_METRIC = Metric("P2 options", "robot", "options of build_model", "values differing", 0.0, 0.0)
CPP_METRIC_TEST = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity" / "metric_test.cpp"
REQUIRED_METRICS_FILE = Path(support.PROJECT_DIR) / "cpp" / "tools" / "parity" / "required_metrics.txt"

CTEST_LOG = f"""[ RUN      ] OptionDefaults.EveryDefaultIsTheValuePythonHas
PARITY|P2 options|-|every default of BuildOptions|values differing|0|0
[       OK ] OptionDefaults.EveryDefaultIsTheValuePythonHas (0 ms)
[ RUN      ] ModelFixture.Something\r
{SAMPLE_LINE}\r
PARITY|P3 mesh|robot|vertices|max abs error (mm)|2.5e-10|1e-09
PARITY|P8 speed|bear|C++ vs Python|speed-up|6|info
Test Passed.
"""


def _make_build_folder(log_text: str | None) -> Path:
    folder = Path(support.make_temp_dir("parity_report"))
    if log_text is not None:
        (folder / LOG_PATH_IN_BUILD_FOLDER).parent.mkdir(parents=True)
        (folder / LOG_PATH_IN_BUILD_FOLDER).write_text(log_text, encoding="utf-8")
    return folder


def test_the_cpp_test_expects_the_sample_line() -> None:
    assert f'"{SAMPLE_LINE}"' in CPP_METRIC_TEST.read_text(encoding="utf-8")


def test_a_metric_line_is_parsed_into_its_fields() -> None:
    assert parse_metric_line(SAMPLE_LINE) == SAMPLE_METRIC
    assert parse_metric_line(SAMPLE_LINE + "\r\n") == SAMPLE_METRIC


def test_tolerance_may_be_info_and_numbers_may_have_an_exponent() -> None:
    assert parse_metric_line("PARITY|P8 speed|bear|C++ vs Python|speed-up|6|info") == Metric(
        "P8 speed", "bear", "C++ vs Python", "speed-up", 6.0, None
    )
    assert parse_metric_line("PARITY|P3 mesh|-|vertices|max abs error (mm)|2.5e-10|1e-09") == Metric(
        "P3 mesh", "-", "vertices", "max abs error (mm)", 2.5e-10, 1e-9
    )


def test_other_lines_are_not_metric_lines() -> None:
    for line in ("", "[ RUN      ] A.B", "PARITY is the tag", "  PARITY|a|b|c|d|1|1", "Test time = 0.07 sec"):
        assert parse_metric_line(line) is None


def test_a_malformed_metric_line_is_an_error_that_quotes_it() -> None:
    for line in ("PARITY|P2|robot|what|metric|0", "PARITY|P2|robot|what|metric|many|0", "PARITY|P2|r|w|m|0|loose"):
        try:
            parse_metric_line(line)
        except ReportError as error:
            assert line in str(error)
        else:
            raise AssertionError(f"accepted: {line}")


def test_the_log_gives_every_metric_in_order() -> None:
    metrics = find_metrics(CTEST_LOG)
    assert [metric.phase for metric in metrics] == ["P2 options", "P2 options", "P3 mesh", "P8 speed"]
    assert metrics[1] == SAMPLE_METRIC


def test_value_above_the_tolerance_fails_and_info_never_does() -> None:
    assert SAMPLE_METRIC.result == "ok"
    assert Metric("p", "c", "w", "m", 1.0, 0.0).result == "FAIL"
    assert Metric("p", "c", "w", "m", 1e-13, 1e-12).result == "ok"
    assert Metric("p", "c", "w", "m", 5.0, None).result == "info"


def test_the_table_has_a_row_per_metric_and_the_totals() -> None:
    report = render_report(find_metrics(CTEST_LOG), "linux-gcc")
    lines = report.splitlines()
    assert lines[0] == "# Parity report: linux-gcc"
    assert lines[2] == "| Phase | Case | What | Metric | Value | Tolerance | Result |"
    assert "| P2 options | robot | options of build_model | values differing | 0 | 0 | ok |" in lines
    assert "| P3 mesh | robot | vertices | max abs error (mm) | 2.5e-10 | 1e-09 | ok |" in lines
    assert "| P8 speed | bear | C++ vs Python | speed-up | 6 | info | info |" in lines
    assert lines[-1] == "4 metrics: 3 ok, 0 FAIL, 1 info"


def test_main_writes_the_report_into_the_build_folder() -> None:
    folder = _make_build_folder(CTEST_LOG)
    assert main([str(folder)]) == EXIT_WITHIN_TOLERANCE
    content = (folder / REPORT_FILE_NAME).read_bytes()
    assert content.decode("utf-8").startswith(f"# Parity report: {folder.name}\n")
    assert b"\r" not in content


def test_main_fails_when_a_metric_is_outside_its_tolerance() -> None:
    folder = _make_build_folder("PARITY|P2 options|-|every default of BuildOptions|values differing|3|0\n")
    assert main([str(folder)]) == EXIT_OUTSIDE_TOLERANCE
    assert "| FAIL |" in (folder / REPORT_FILE_NAME).read_text(encoding="utf-8")


def test_main_reads_another_log_when_given_one() -> None:
    folder = _make_build_folder(None)
    log_path = folder / "saved.txt"
    log_path.write_text(CTEST_LOG, encoding="utf-8")
    assert main([str(folder), "--log", str(log_path)]) == EXIT_WITHIN_TOLERANCE


def test_main_refuses_a_missing_log_a_log_without_metrics_and_a_malformed_line() -> None:
    assert main([str(_make_build_folder(None))]) == EXIT_UNUSABLE_LOG
    assert main([str(_make_build_folder("[  PASSED  ] 3 tests.\n"))]) == EXIT_UNUSABLE_LOG
    malformed = _make_build_folder("PARITY|P2 options|-|what|metric|0\n")
    assert main([str(malformed)]) == EXIT_UNUSABLE_LOG
    assert not (malformed / REPORT_FILE_NAME).exists()


def test_the_required_list_of_a_run_is_what_the_run_printed() -> None:
    folder = _make_build_folder(CTEST_LOG)
    required_path = folder / "required.txt"
    assert main([str(folder), "--write-required", str(required_path)]) == EXIT_WITHIN_TOLERANCE
    assert read_required_metrics(required_path)[("P2 options", "options of build_model", "values differing")] == 1
    assert main([str(folder), "--require", str(required_path)]) == EXIT_WITHIN_TOLERANCE


def test_a_required_metric_the_run_did_not_print_fails_the_report() -> None:
    folder = _make_build_folder(CTEST_LOG)
    required_path = folder / "required.txt"
    required_path.write_text("P3 mesh|vertices|max abs error (mm)|2\nP5 packing|pieces|pieces differing|1\n")
    assert main([str(folder), "--require", str(required_path)]) == EXIT_OUTSIDE_TOLERANCE
    report = (folder / REPORT_FILE_NAME).read_text(encoding="utf-8")
    assert "- P3 mesh / vertices / max abs error (mm): 1 of 2 printed" in report
    assert "- P5 packing / pieces / pieces differing: 0 of 1 printed" in report


def test_a_malformed_required_list_is_refused() -> None:
    folder = _make_build_folder(CTEST_LOG)
    required_path = folder / "required.txt"
    required_path.write_text("P3 mesh|vertices|max abs error (mm)\n")
    assert main([str(folder), "--require", str(required_path)]) == EXIT_UNUSABLE_LOG


def test_the_committed_required_list_can_be_read() -> None:
    required = read_required_metrics(REQUIRED_METRICS_FILE)
    assert required[("P8 fingerprint", "canonical fingerprint of the pieces", "fingerprints differing")] == 3


if __name__ == "__main__":
    support.run_tests(globals())
