"""The builds that P8.2 runs with Python and with the C++ program itb (docs/cpp_port/PLAN.md, P8.2): every golden case
of tests/fixtures/public/golden_cases.json and every option set of the Python refactor's diff scripts
(packing_chain_fixtures.OPTION_SETS), each built into its own folder with the same arguments on both sides.

Python is always run with --save-model (its pieces, for the piece comparison) and itb with --save-model-json.
"""

import json
import subprocess
import sys
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path

from parity.packing_chain_fixtures import HAND_BUILT_LAYOUT, LAYOUT_NAME, LAYOUT_PLACEHOLDER, OPTION_SETS

PROJECT_DIR = Path(__file__).resolve().parents[3]
CLI_SCRIPT = PROJECT_DIR / "model_to_bricks.py"
PUBLIC_FIXTURES_DIR = PROJECT_DIR / "tests" / "fixtures" / "public"
GOLDEN_CASES_FILE = PUBLIC_FIXTURES_DIR / "golden_cases.json"
FIXTURES_PLACEHOLDER = "{fixtures}"
OUTDIR_OPTION = "--outdir"
PYTHON_MODEL_OPTION = "--save-model"
CPP_MODEL_OPTION = "--save-model-json"
PYTHON_FOLDER = "python"
CPP_FOLDER = "cpp"


@dataclass(frozen=True)
class BuildCase:
    """One build: its name and its command line arguments without --outdir (the model file first)."""

    name: str
    arguments: tuple[str, ...]


@dataclass(frozen=True)
class BuildRun:
    """One build of a case by one side: the command and the folder it writes to."""

    command: tuple[str, ...]
    outdir: Path


def without_outdir(arguments: Sequence[str]) -> list[str]:
    """The arguments without `--outdir <folder>`."""
    kept: list[str] = []
    skip_next = False
    for argument in arguments:
        if skip_next:
            skip_next = False
        elif argument == OUTDIR_OPTION:
            skip_next = True
        else:
            kept.append(argument)
    return kept


def golden_build_cases() -> list[BuildCase]:
    """The golden cases: the model of the fixtures folder first, {fixtures} filled in."""
    cases = json.loads(GOLDEN_CASES_FILE.read_text(encoding="utf-8"))["cases"]
    return [
        BuildCase(
            case["name"],
            (
                str(PUBLIC_FIXTURES_DIR / case["model"]),
                *(
                    argument.replace(FIXTURES_PLACEHOLDER, str(PUBLIC_FIXTURES_DIR))
                    for argument in without_outdir(case["arguments"])
                ),
            ),
        )
        for case in cases
    ]


def option_set_build_cases(layout_path: Path) -> list[BuildCase]:
    """The option sets of the diff scripts, {fixtures} and {layout} filled in (the layout written to layout_path)."""
    layout_path.write_text(HAND_BUILT_LAYOUT, encoding="utf-8", newline="\n")
    return [
        BuildCase(
            name,
            tuple(
                argument.replace(FIXTURES_PLACEHOLDER, str(PUBLIC_FIXTURES_DIR)).replace(
                    LAYOUT_PLACEHOLDER, str(layout_path)
                )
                for argument in without_outdir(arguments)
            ),
        )
        for name, arguments in OPTION_SETS.items()
    ]


def all_build_cases(workdir: Path) -> list[BuildCase]:
    """Every build P8.2 compares, golden cases first; the hand-built layout is written into workdir."""
    workdir.mkdir(parents=True, exist_ok=True)
    return golden_build_cases() + option_set_build_cases(workdir / LAYOUT_NAME)


def python_run(case: BuildCase, workdir: Path) -> BuildRun:
    """model_to_bricks.py's build of a case into workdir/<case>/python."""
    outdir = workdir / case.name / PYTHON_FOLDER
    extra = [] if PYTHON_MODEL_OPTION in case.arguments else [PYTHON_MODEL_OPTION]
    command = (sys.executable, str(CLI_SCRIPT), *case.arguments, *extra, OUTDIR_OPTION, str(outdir))
    return BuildRun(command, outdir)


def cpp_run(itb_program: Path, case: BuildCase, workdir: Path) -> BuildRun:
    """itb's build of a case into workdir/<case>/cpp."""
    outdir = workdir / case.name / CPP_FOLDER
    command = (str(itb_program), *case.arguments, CPP_MODEL_OPTION, OUTDIR_OPTION, str(outdir))
    return BuildRun(command, outdir)


def run_build(run: BuildRun) -> int:
    """Runs a build from the project folder (its console output is in the folder's run_log.txt); its exit code."""
    process = subprocess.run(run.command, capture_output=True, check=False, cwd=PROJECT_DIR)
    return process.returncode
