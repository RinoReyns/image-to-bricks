"""The committed buy lists of the golden builds with --stock (Gate P7, the C++ CSV writers).

`<case>.expected_buy_list.csv` must be the file Python's `Stock.write_report` writes for the committed model file of
the case, counted from its final pieces as `cli.write_stock_report` does. The C++ test `CsvWritersFixture` compares its
own buy list with these files.

    python tests/test_cpp_csv_writers_fixtures.py
"""

import os
import sys
import tempfile
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.model_json import model_from_json_text

from image_to_bricks.stock import Stock

FIXTURES_DIR = Path(support.PUBLIC_FIXTURES_DIR)
PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
MODEL_FILE_NAME = "build_model.model.json"
STOCK_PATH = FIXTURES_DIR / "stock.csv"
CASES_WITH_STOCK = ("robot", "frog")  # golden_cases.json: the builds with --stock


def written_buy_list_lines(case_name: str) -> list[str]:
    """The lines of the buy list Python writes for the committed model of a golden case, counted against the stock."""
    model = model_from_json_text((PARITY_DATA_DIR / case_name / MODEL_FILE_NAME).read_text(encoding="utf-8"))
    final_stock = Stock.from_csv(str(STOCK_PATH)).recount(model.bricks)
    with tempfile.TemporaryDirectory() as folder:
        buy_path = Path(folder) / "buy_list.csv"
        final_stock.write_report(str(Path(folder) / "stock_report.csv"), str(buy_path))
        return support.read_text_lines(str(buy_path))


def test_committed_buy_lists_are_the_files_python_writes() -> None:
    for case_name in CASES_WITH_STOCK:
        expected_path = FIXTURES_DIR / f"{case_name}.expected_buy_list.csv"
        assert support.read_text_lines(str(expected_path)) == written_buy_list_lines(case_name), case_name


def test_committed_buy_lists_end_with_the_total_of_the_pieces_to_buy() -> None:
    for case_name in CASES_WITH_STOCK:
        lines = support.read_text_lines(str(FIXTURES_DIR / f"{case_name}.expected_buy_list.csv"))
        quantities = [int(line.split(",")[5]) for line in lines[1:-2]]
        assert lines[-2] == "" and lines[-1] == f"TOTAL PIECES,,,,,{sum(quantities)},", case_name


if __name__ == "__main__":
    support.run_tests(globals())
