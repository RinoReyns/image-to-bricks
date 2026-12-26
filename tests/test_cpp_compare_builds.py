"""cpp/tools/parity/compare_builds.py with a stock (Gate P6): the stock report of the committed model files of the
golden cases built with --stock, and how a difference is reported (no mesh library needed).

    python tests/test_cpp_compare_builds.py
"""

import dataclasses
import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.compare_builds import EXIT_DIFFERENT, EXIT_EQUAL, compare_model_with_case, main
from parity.model_json import model_from_json_text, model_to_json_text
from parity.stage_model import MODEL_FILE_NAME

from image_to_bricks.model import LegoModel

FIXTURES_DIR = Path(support.PUBLIC_FIXTURES_DIR)
PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
STOCK_PATH = FIXTURES_DIR / "stock.csv"
CASES_WITH_STOCK = ("robot", "frog")  # golden_cases.json: the builds with --stock


def committed_model(case_name: str) -> LegoModel:
    """The committed model file of a golden case (the file the C++ full build must write byte for byte)."""
    return model_from_json_text((PARITY_DATA_DIR / case_name / MODEL_FILE_NAME).read_text(encoding="utf-8"))


def test_committed_model_files_have_the_golden_stock_report() -> None:
    for case_name in CASES_WITH_STOCK:
        problems = compare_model_with_case(committed_model(case_name), case_name, FIXTURES_DIR, STOCK_PATH)
        assert problems == [], f"{case_name}: {problems}"


def test_a_piece_of_another_colour_is_reported_in_the_stock_report() -> None:
    model = committed_model("robot")
    model.bricks[0] = dataclasses.replace(model.bricks[0], color=model.bricks[0].color + 1)
    problems = compare_model_with_case(model, "robot", FIXTURES_DIR, STOCK_PATH)
    assert "stock report" in {problem.split(" line")[0] for problem in problems}, problems


def test_a_case_without_a_frozen_stock_report_is_a_difference() -> None:
    problems = compare_model_with_case(committed_model("bear"), "bear", FIXTURES_DIR, STOCK_PATH)
    assert problems == ["stock report: the case has no bear.expected_stock_report.csv"]


def test_command_line_compares_the_stock_report_with_stock() -> None:
    model = committed_model("frog")
    path = Path(support.make_temp_dir("compare_builds")) / "model.json"
    path.write_text(model_to_json_text(model), encoding="utf-8")
    assert main([str(path), "--case", "frog", "--stock", str(STOCK_PATH)]) == EXIT_EQUAL
    assert main([str(path), "--case", "robot", "--stock", str(STOCK_PATH)]) == EXIT_DIFFERENT


if __name__ == "__main__":
    support.run_tests(globals())
