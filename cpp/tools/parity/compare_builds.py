"""Compare a model file written by the C++ port (the format of model_json.py) with the frozen results of a
golden case: the model's fingerprint (`tests/support.fingerprint_model`), its inventory CSV and, for a build with a
stock, its stock report CSV (counted from the final pieces, as `cli.write_stock_report` does).

    python cpp/tools/parity/compare_builds.py MODEL.json --case robot --stock tests/fixtures/public/stock.csv

Exit code 0 when everything is equal, 1 when something differs (each difference is printed), 2 for an unreadable file.
"""

import argparse
import sys
import tempfile
from collections.abc import Sequence
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tests"))  # support.fingerprint_model

import support
from parity.model_json import model_from_json_text

from image_to_bricks.model import LegoModel, export_inventory_csv
from image_to_bricks.stock import Stock

EXIT_EQUAL = 0
EXIT_DIFFERENT = 1
EXIT_UNREADABLE = 2
FINGERPRINT_SUFFIX = "expected_fingerprint.txt"
INVENTORY_SUFFIX = "expected_inventory.csv"
STOCK_REPORT_SUFFIX = "expected_stock_report.csv"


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


def main(arguments: Sequence[str]) -> int:
    """The command line; returns the exit code."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("model_json", type=Path, help="the model file written by the C++ port")
    parser.add_argument("--case", required=True, help="golden case to compare with, such as robot, frog or bear")
    parser.add_argument("--fixtures-dir", type=Path, default=Path(support.PUBLIC_FIXTURES_DIR))
    parser.add_argument("--stock", type=Path, help="the --stock file of the build: also compare the stock report")
    options = parser.parse_args(arguments)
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
