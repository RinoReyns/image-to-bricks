"""Compare builds of the C++ port with the Python pipeline.

With --itb (P8.2, docs/cpp_port/PLAN.md): build every golden case and every option set of the diff scripts
(build_cases.py) with model_to_bricks.py and with itb, each into <workdir>/<case>/python and .../cpp, and compare the
pieces, the CSV files, the logs (log_compare.py, with the listed exceptions), the picture files and the instruction PDF
(build_outputs.py). Every comparison prints a metric line `PARITY|P8|<case>|<what>|<metric>|<value>|0` (report.py
collects them) and the first differences.

    python cpp/tools/parity/compare_builds.py --itb cpp/build/linux-gcc/apps/itb/itb --workdir p8_builds_1

With a model file instead: compare a model file written by the C++ port (the format of model_json.py) with the frozen
results of a golden case: the model's fingerprint (`tests/support.fingerprint_model`), its inventory CSV and, for a
build with a stock, its stock report CSV (counted from the final pieces, as `cli.write_stock_report` does).

    python cpp/tools/parity/compare_builds.py MODEL.json --case robot --stock tests/fixtures/public/stock.csv

Exit code 0 when everything is equal, 1 when something differs (each difference is printed), 2 for an unreadable file
or a build that failed.
"""

import argparse
import sys
import tempfile
from collections.abc import Callable, Sequence
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tests"))  # support.fingerprint_model

import support
from parity.build_cases import BuildCase, all_build_cases, cpp_run, python_run, run_build
from parity.build_outputs import compare_csv_files, compare_pdf_files, compare_picture_files, compare_pieces
from parity.log_compare import compare_logs
from parity.model_json import model_from_json_text
from parity.parallel_jobs import worker_count

from image_to_bricks.model import LegoModel, export_inventory_csv
from image_to_bricks.stock import Stock

EXIT_EQUAL = 0
EXIT_DIFFERENT = 1
EXIT_UNREADABLE = 2
FINGERPRINT_SUFFIX = "expected_fingerprint.txt"
INVENTORY_SUFFIX = "expected_inventory.csv"
STOCK_REPORT_SUFFIX = "expected_stock_report.csv"
METRIC_PHASE = "P8"
DIFFERENCES_SHOWN = 8  # differences printed per comparison and case


@dataclass(frozen=True)
class Comparison:
    """One comparison of the two builds of a case: its name and metric in the metric line, and the function that lists
    the differences of two output folders (Python's, C++'s)."""

    what: str
    metric: str
    differences: Callable[[Path, Path], list[str]]


COMPARISONS = (
    Comparison("pieces", "fingerprints differing", compare_pieces),
    Comparison("CSV files", "files differing", compare_csv_files),
    Comparison("log", "lines differing", compare_logs),
    Comparison("pictures", "files differing", compare_picture_files),
    Comparison("instruction PDF", "pages or files differing", compare_pdf_files),
)


def compare_fingerprint(model: LegoModel, expected_path: Path) -> list[str]:
    """One line when the fingerprint of `model` differs from the frozen one in `expected_path`, else []."""
    expected = expected_path.read_text(encoding="utf-8").strip()
    actual = support.fingerprint_model(model)
    return [] if actual == expected else [f"fingerprint: expected {expected}, got {actual}"]


def first_difference(name: str, expected_lines: list[str], actual_lines: list[str]) -> list[str]:
    """The first differing line of two CSV texts named `name`, or the line counts when one is longer, else []."""
    if actual_lines == expected_lines:
        return []
    for line_number, (expected, actual) in enumerate(zip(expected_lines, actual_lines, strict=False), start=1):
        if expected != actual:
            return [f"{name} line {line_number}: expected '{expected}', got '{actual}'"]
    return [f"{name}: {len(expected_lines)} expected lines, {len(actual_lines)} actual lines"]


def compare_inventory(model: LegoModel, expected_path: Path) -> list[str]:
    """The first differing line of the inventory CSV of `model` and the frozen one in `expected_path`, else []."""
    with tempfile.TemporaryDirectory() as folder:
        inventory_path = Path(folder) / "inventory.csv"
        export_inventory_csv(model, str(inventory_path))
        actual_lines = support.read_text_lines(str(inventory_path))
    return first_difference("inventory", support.read_text_lines(str(expected_path)), actual_lines)


def compare_stock_report(model: LegoModel, stock_path: Path, expected_path: Path) -> list[str]:
    """The first differing line of the stock report of `model` (the stock file's pieces, used by the model's final
    pieces) and the frozen one in `expected_path`, else []; one line when the case has no frozen stock report."""
    if not expected_path.is_file():
        return [f"stock report: the case has no {expected_path.name}"]
    with tempfile.TemporaryDirectory() as folder:
        report_path, buy_path = Path(folder) / "stock_report.csv", Path(folder) / "buy_list.csv"
        Stock.from_csv(str(stock_path)).recount(model.bricks).write_report(str(report_path), str(buy_path))
        actual_lines = support.read_text_lines(str(report_path))
    return first_difference("stock report", support.read_text_lines(str(expected_path)), actual_lines)


def compare_model_with_case(
    model: LegoModel, case_name: str, fixtures_dir: Path, stock_path: Path | None = None
) -> list[str]:
    """Every difference between `model` and the frozen results of the golden case `case_name` ([] = equal); with
    `stock_path` (the build's --stock file) also the stock report."""
    problems = compare_fingerprint(model, fixtures_dir / f"{case_name}.{FINGERPRINT_SUFFIX}") + compare_inventory(
        model, fixtures_dir / f"{case_name}.{INVENTORY_SUFFIX}"
    )
    if stock_path is not None:
        problems += compare_stock_report(model, stock_path, fixtures_dir / f"{case_name}.{STOCK_REPORT_SUFFIX}")
    return problems


def build_both_sides(case: BuildCase, itb_program: Path, workdir: Path) -> list[str]:
    """Builds a case with Python and with itb; a line per side whose build failed."""
    failed = []
    for side, run in (("Python", python_run(case, workdir)), ("C++", cpp_run(itb_program, case, workdir))):
        exit_code = run_build(run)
        if exit_code != 0:
            failed.append(f"{case.name}: the {side} build failed with exit code {exit_code}, see {run.outdir}")
    return failed


def compare_case(case: BuildCase, workdir: Path) -> int:
    """Prints the metric line and the first differences of every comparison of a case; returns the differences."""
    python_dir, cpp_dir = python_run(case, workdir).outdir, cpp_run(Path(), case, workdir).outdir
    total = 0
    for comparison in COMPARISONS:
        differences = comparison.differences(python_dir, cpp_dir)
        print(f"PARITY|{METRIC_PHASE}|{case.name}|{comparison.what}|{comparison.metric}|{len(differences)}|0")
        for difference in differences[:DIFFERENCES_SHOWN]:
            print(f"  {case.name} {comparison.what}: {difference}")
        total += len(differences)
    return total


def compare_all_builds(itb_program: Path, workdir: Path, case_names: Sequence[str]) -> int:
    """Builds and compares the cases (all, or the ones named); returns the exit code."""
    cases = [case for case in all_build_cases(workdir) if not case_names or case.name in case_names]
    with ThreadPoolExecutor(worker_count(len(cases))) as pool:
        failures = [
            line
            for lines in pool.map(lambda case: build_both_sides(case, itb_program, workdir), cases)
            for line in lines
        ]
    if failures:
        print("\n".join(failures))
        return EXIT_UNREADABLE
    different = sum(compare_case(case, workdir) for case in cases)
    print(f"{len(cases)} builds compared: " + ("differences, see above" if different else "equal"))
    return EXIT_DIFFERENT if different else EXIT_EQUAL


def parse_arguments(arguments: Sequence[str]) -> argparse.Namespace:
    """The command line: a model file and --case, or --itb and --workdir."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("model_json", type=Path, nargs="?", help="the model file written by the C++ port")
    parser.add_argument("--case", help="golden case to compare with, such as robot, frog or bear")
    parser.add_argument("--fixtures-dir", type=Path, default=Path(support.PUBLIC_FIXTURES_DIR))
    parser.add_argument("--stock", type=Path, help="the --stock file of the build: also compare the stock report")
    parser.add_argument("--itb", type=Path, help="the C++ program: build and compare every case with it")
    parser.add_argument("--workdir", type=Path, help="with --itb: a new folder for the builds")
    parser.add_argument("--only", action="append", default=[], help="with --itb: build only this case (repeatable)")
    options = parser.parse_args(arguments)
    if options.itb is not None:
        if options.workdir is None or options.workdir.exists():
            parser.error("--itb needs --workdir, a folder that does not exist yet")
    elif options.model_json is None or options.case is None:
        parser.error("give a model file and --case, or --itb and --workdir")
    return options


def main(arguments: Sequence[str]) -> int:
    """The command line; returns the exit code."""
    options = parse_arguments(arguments)
    if options.itb is not None:
        return compare_all_builds(options.itb.resolve(), options.workdir.resolve(), options.only)
    try:
        model = model_from_json_text(options.model_json.read_text(encoding="utf-8"))
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"{options.model_json}: cannot be read as a model file: {error}")
        return EXIT_UNREADABLE
    problems = compare_model_with_case(model, options.case, options.fixtures_dir, options.stock)
    compared = "fingerprint, inventory and stock report" if options.stock else "fingerprint and inventory"
    print("\n".join(problems) if problems else f"{options.case}: {compared} are equal")
    return EXIT_DIFFERENT if problems else EXIT_EQUAL


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
