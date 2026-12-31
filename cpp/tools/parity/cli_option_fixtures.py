"""The command line of `model_to_bricks.py` as a parity fixture, `cpp/tests/parity_data/cli_options.json`: the C++
program `itb` must have the same options (name, kind, default, choices), turn the same arguments into the same build
options and refuse a wrong command line with the same message.

The file has three parts: "options" is one entry per option of the argparse parser, "settings" is a few command lines
with the build options they set (only the values that differ from `BuildOptions()`), and "errors" is a few wrong
command lines with the exit code and the message. `make_stage_fixtures.py` writes the file and `--check` finds it
stale.

    python cpp/tools/parity/cli_option_fixtures.py    show how the committed file differs from what this Python writes
"""

import argparse
import contextlib
import difflib
import io
import json
import re
import sys
from collections.abc import Mapping, Sequence
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks

from parity.option_defaults import encode_option_values
from parity.stage_encoding import write_fixture_file

from image_to_bricks import cli
from image_to_bricks.options import BuildOptions

CLI_OPTIONS_FILE_NAME = "cli_options.json"
INPUT_FILE = "model.glb"  # a file name only: these command lines are read, never run
EXIT_FAILED = 1
EXIT_WRONG_USAGE = 2

SETTING_CASES: Mapping[str, tuple[str, ...]] = {
    "defaults": (),
    "boxes": (
        "--paint",
        "74:75,4:5,11:12=Black",
        "--paint-deep",
        "1:2,3:4,5:6=Red",
        "--front-oval",
        "10:20,5:15=Black,White",
        "--drop-box",
        "1:2,3:4,5:6",
        "--drop-box",
        "7:8,9:10,11:12",
        "--l-skip-box",
        "2:3,4:5,6:7",
        "--thicken-box",
        "1:5,2:6,3:7",
        "--thicken-sheet-box",
        "8:9,1:2,3:4",
        "--accent",
        "44:48,10:13,17:22=Chrome Silver:1x2:P121 plate with ball",
    ),
    "colours": (
        "--colors",
        "Red,Blue,White",
        "--color-alias",
        "Dark Red=Red",
        "--trim-colors",
        "Red",
        "--missing-rgb",
        "10,20,30",
        "--max-colors",
        "5",
    ),
    "base": (
        "--base",
        "3",
        "--base-color",
        "Green",
        "--base-shape",
        "rounded",
        "--base-margin",
        "2",
        "--base-zone",
        "Blue=pond:right:18",
        "--base-seed",
        "7",
    ),
    "shape and repair": (
        "--voxel-supersample",
        "3",
        "--voxel-thin-threshold",
        "0.1",
        "--open-gaps",
        "--fill-pinholes",
        "4",
        "--prefer-bricks",
        "--use-l-pieces",
        "--cleanup-small",
    ),
}

ERROR_CASES: Mapping[str, tuple[str, ...]] = {
    "unknown option": ("--zzz",),
    "missing value": ("--outdir",),
    "wrong choice": ("--base-shape", "square"),
    "wrong number": ("--target-studs", "many"),
    "wrong pair": ("--carve-gap", "1"),
    "wrong ratio": ("--voxel-threshold", "x"),
    "seed too large": ("--base-seed", "2147483648"),
    "box without colour": ("--paint", "1:2,3:4,5:6"),
    "unknown colour": ("--colors", "Plaid"),
    "wrong box": ("--drop-box", "1:2"),
}


CHOICES_LIST = re.compile(r"\(choose from (?P<choices>[^)]*)\)")


def _quote_choices(message: str) -> str:
    """The message with its choices quoted as newer Pythons write them (older ones print them bare)."""

    def quote(match: re.Match[str]) -> str:
        names = [name.strip().strip("'") for name in match.group("choices").split(",")]
        return "(choose from " + ", ".join(f"'{name}'" for name in names) + ")"

    return CHOICES_LIST.sub(quote, message)


def _kind(action: argparse.Action) -> str | None:
    """How the option takes its values; None for one value, the last one given wins."""
    if isinstance(action, argparse._StoreTrueAction):
        return "flag"
    if isinstance(action, argparse._AppendAction):
        return "list"
    return {"?": "optional", 2: "pair"}.get(action.nargs)


def _is_unset(default: object) -> bool:
    """True for the default of an option that has none: None, False (a flag) or an empty list (a repeatable option)."""
    return default is None or default is False or default == []


def _option_entry(action: argparse.Action, *, common: bool) -> dict[str, object]:
    """The entry of one option; what is the same for most options (no choices, no default) is left out."""
    entry: dict[str, object] = {"name": action.option_strings[0]}
    for key, value in (
        ("kind", _kind(action)),
        ("default", None if _is_unset(action.default) else str(action.default)),
        ("const", None if action.const in (None, True) else str(action.const)),
        ("choices", [str(choice) for choice in action.choices] if action.choices else None),
        ("common", True if common else None),
    ):
        if value is not None:
            entry[key] = value
    return entry


def option_entries() -> list[dict[str, object]]:
    """One entry per option of the parser, in the order of --help (without the input file and -h)."""
    parser = cli.build_argument_parser()
    common_names = cli.COMMON_OPTIONS
    return [
        _option_entry(action, common=action.option_strings[0] in common_names)
        for action in parser._actions
        if action.option_strings and action.option_strings != ["-h", "--help"]
    ]


def _changed_values(value: object, default: object) -> object:
    """The part of an encoded options dict that differs from the defaults; None when nothing differs."""
    if not (isinstance(value, dict) and isinstance(default, dict)):
        return None if value == default else value
    changed = {key: _changed_values(inner, default.get(key)) for key, inner in value.items()}
    return {key: inner for key, inner in changed.items() if inner is not None} or None


def setting_entry(arguments: tuple[str, ...]) -> dict[str, object]:
    """The options that a command line sets, only the values that differ from the defaults."""
    parser = cli.build_argument_parser()
    parsed = parser.parse_args([INPUT_FILE, *arguments])
    options = encode_option_values(cli.options_from_arguments(parsed))
    changed = _changed_values(options, encode_option_values(BuildOptions()))
    return {"argv": list(arguments), "changed": changed or {}}


def error_entry(arguments: tuple[str, ...]) -> dict[str, object]:
    """The exit code and the message that a wrong command line ends with, without the program name in front of it."""
    parser = cli.build_argument_parser()
    stderr = io.StringIO()
    try:
        with contextlib.redirect_stderr(stderr):
            cli.options_from_arguments(parser.parse_args([INPUT_FILE, *arguments]))
    except SystemExit as stop:
        if isinstance(stop.code, str):
            return {"argv": list(arguments), "exit": EXIT_FAILED, "message": stop.code}
        message = stderr.getvalue().strip().splitlines()[-1]
        error_text = message.split(": error: ", 1)[1]
        return {"argv": list(arguments), "exit": EXIT_WRONG_USAGE, "message": _quote_choices(error_text)}
    raise ValueError(f"{arguments} is a valid command line")


def cli_options_text() -> str:
    """The text of the fixture file (LF line ends, a final newline): one line for each option and case."""

    def lines(entries: Sequence[object]) -> str:
        return ",\n".join("  " + json.dumps(entry, allow_nan=False) for entry in entries)

    return (
        '{\n "options": [\n' + lines(option_entries()) + "\n ],\n"
        ' "settings": {\n'
        + ",\n".join(
            f"  {json.dumps(name)}: {json.dumps(setting_entry(argv), allow_nan=False)}"
            for name, argv in SETTING_CASES.items()
        )
        + "\n },\n"
        ' "errors": {\n'
        + ",\n".join(
            f"  {json.dumps(name)}: {json.dumps(error_entry(argv), allow_nan=False)}"
            for name, argv in ERROR_CASES.items()
        )
        + "\n }\n}\n"
    )


def write_cli_options_file(parity_data_dir: Path) -> Path:
    """Write the fixture file into parity_data_dir (next to the case folders); returns its path."""
    path = parity_data_dir / CLI_OPTIONS_FILE_NAME
    write_fixture_file(path, cli_options_text().encode("utf-8"))
    return path


def main() -> int:
    """Print how the committed fixture file differs from what this Python writes; 0 when it does not."""
    committed_file = Path(__file__).resolve().parents[2] / "tests" / "parity_data" / CLI_OPTIONS_FILE_NAME
    committed = committed_file.read_text(encoding="utf-8").replace("\r\n", "\n").splitlines()
    fresh = cli_options_text().splitlines()
    difference = list(
        difflib.unified_diff(committed, fresh, "committed", f"this Python {sys.version.split()[0]}", lineterm="")
    )
    print("\n".join(difference) if difference else "the committed file is what this Python writes")
    return 1 if difference else 0


if __name__ == "__main__":
    sys.exit(main())
