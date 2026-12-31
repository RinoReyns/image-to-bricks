"""cpp/tools/parity/cli_option_fixtures.py: the command line of model_to_bricks.py as a parity fixture
(cli_options.json), checked against the committed file and the argparse parser (no mesh library needed)."""

import json
import os
import sys
from pathlib import Path
from typing import Any

import support

support.stub_mesh_libraries()
sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.cli_option_fixtures import (
    CLI_OPTIONS_FILE_NAME,
    ERROR_CASES,
    EXIT_FAILED,
    EXIT_WRONG_USAGE,
    SETTING_CASES,
    cli_options_text,
    error_entry,
    option_entries,
    setting_entry,
    write_cli_options_file,
)
from parity.fixture_compare import describe_stale_fixtures

from image_to_bricks import cli

COMMITTED_FILE = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / CLI_OPTIONS_FILE_NAME
EXPECTED_OPTION_COUNT = 88


def _dump() -> dict[str, Any]:
    dump: dict[str, Any] = json.loads(cli_options_text())
    return dump


def test_committed_file_is_what_the_tool_writes() -> None:
    committed = COMMITTED_FILE.read_text(encoding="utf-8").replace("\r\n", "\n")
    assert committed == cli_options_text(), (
        "cpp/tests/parity_data/cli_options.json is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_every_option_of_the_parser_is_listed_once_in_the_order_of_the_help() -> None:
    names = [entry["name"] for entry in option_entries()]
    assert len(names) == EXPECTED_OPTION_COUNT
    assert len(set(names)) == len(names)
    assert names[0] == "--outdir"


def test_an_option_lists_only_what_is_not_the_usual() -> None:
    entries = {entry["name"]: entry for entry in option_entries()}
    assert entries["--hollow"] == {"name": "--hollow", "kind": "flag", "common": True}
    assert entries["--base-shape"]["choices"] == ["rect", "rounded"]
    assert entries["--base"]["kind"] == "optional"
    assert entries["--base"]["const"] == "2"
    assert entries["--carve-gap"]["kind"] == "pair"
    assert entries["--paint"]["kind"] == "list"
    assert "default" not in entries["--paint"]
    assert entries["--target-studs"]["default"] == "32"


def test_common_options_are_those_the_help_lists_first() -> None:
    common = {entry["name"] for entry in option_entries() if entry.get("common")}
    assert common == set(cli.COMMON_OPTIONS)


def test_a_setting_case_lists_only_the_values_that_differ_from_the_defaults() -> None:
    assert setting_entry(()) == {"argv": [], "changed": {}}
    changed = setting_entry(("--open-gaps",))["changed"]
    assert changed == {"shape": {"open_gaps": True}}


def test_every_setting_case_changes_something_except_the_defaults() -> None:
    for name, arguments in SETTING_CASES.items():
        assert bool(setting_entry(arguments)["changed"]) == bool(arguments), name


def test_an_argparse_error_has_exit_code_two_and_a_message_without_the_program_name() -> None:
    entry = error_entry(("--base-shape", "square"))
    assert entry["exit"] == EXIT_WRONG_USAGE
    assert entry["message"] == "argument --base-shape: invalid choice: 'square' (choose from 'rect', 'rounded')"


def test_a_refused_value_has_exit_code_one_and_the_text_of_the_message() -> None:
    entry = error_entry(("--drop-box", "1:2"))
    assert entry["exit"] == EXIT_FAILED
    assert str(entry["message"]).startswith("--drop-box must look like")


def test_every_error_case_is_refused() -> None:
    for name, arguments in ERROR_CASES.items():
        assert error_entry(arguments)["exit"] in (EXIT_FAILED, EXIT_WRONG_USAGE), name


def test_a_valid_command_line_is_not_an_error_case() -> None:
    try:
        error_entry(("--open-gaps",))
    except ValueError as error:
        assert "valid command line" in str(error)
    else:
        raise AssertionError("a valid command line was taken for a wrong one")


def test_file_is_written_next_to_the_cases_with_lf_line_ends() -> None:
    folder = Path(support.make_temp_dir("cli_options"))
    path = write_cli_options_file(folder)
    assert path == folder / CLI_OPTIONS_FILE_NAME
    content = path.read_bytes()
    assert content == cli_options_text().encode("utf-8")
    assert b"\r" not in content
    assert content.endswith(b"}\n")


def test_check_finds_a_stale_or_missing_file() -> None:
    fresh = Path(support.make_temp_dir("cli_options_fresh"))
    write_cli_options_file(fresh)
    committed = Path(support.make_temp_dir("cli_options_committed"))
    assert describe_stale_fixtures(committed, fresh) == [f"missing (not committed): {CLI_OPTIONS_FILE_NAME}"]
    (committed / CLI_OPTIONS_FILE_NAME).write_text('{"options": []}\n', encoding="utf-8")
    assert [line.split("\n")[0] for line in describe_stale_fixtures(committed, fresh)] == [
        f"differs: {CLI_OPTIONS_FILE_NAME}"
    ]
    write_cli_options_file(committed)
    assert describe_stale_fixtures(committed, fresh) == []


if __name__ == "__main__":
    support.run_tests(globals())
