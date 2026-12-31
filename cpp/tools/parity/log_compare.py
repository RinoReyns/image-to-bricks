"""The log comparison of P8.2 (docs/cpp_port/ARCHITECTURE.md, "Log comparison"): the console log of a Python build
(`<outdir>/run_log.txt`, written by cli._Tee) against the one of the same build by itb, line for line (E0), after the
listed exceptions are taken out of both.

The exceptions are the lines only Python prints and the parts of a line that differ by nature:
- the first line, the command that was run;
- tqdm's progress bar "Colouring voxels" (one line of carriage returns);
- "  saved colour debug: <file>" (the colour debug pictures, COLOR_DEBUG; not ported);
- the six lines of --debug's "Brick placement verification" (not ported, PLAN.md P7);
- the time of a tie repair phase ("done in N s");
- the output folder, which differs between the two builds, and the model file's extension (.pkl / .json).
"""

import difflib
import re
from collections.abc import Sequence
from pathlib import Path

LOG_FILE_NAME = "run_log.txt"
OUTDIR_PLACEHOLDER = "{outdir}"
MODEL_FILE_PLACEHOLDER = "_model.<file>"
COMMAND_LINE_COUNT = 1  # the log starts with the command
DIFFERENCES_SHOWN = 6  # differing lines printed per build
SKIPPED_LINE_PATTERNS = (
    re.compile(r"^\r?Colouring voxels:"),
    re.compile(r"^  saved colour debug: "),
    re.compile(r"^Brick placement verification:$"),
    re.compile(r"^  (expected occupied|reconstructed|missing|extra|overlapping) cells: \d+$"),
)
PHASE_TIME_PATTERN = re.compile(r"done in \d+ s")
PHASE_TIME_TEXT = "done in N s"
MODEL_FILE_PATTERN = re.compile(r"_model\.(pkl|json)$")


def is_skipped_line(line: str) -> bool:
    """Whether a line is one of the listed exceptions that only Python prints."""
    return any(pattern.search(line) for pattern in SKIPPED_LINE_PATTERNS)


def normalised_log_lines(log_text: str, outdir: Path) -> list[str]:
    """The lines of a log without the exceptions: no command line and no skipped line, the output folder as {outdir},
    the phase times as N and the model file's extension as <file>. Lines are split at line feeds only, so that a
    progress bar's carriage returns stay in its line."""
    lines = log_text.replace("\r\n", "\n").split("\n")[COMMAND_LINE_COUNT:]
    normalised = []
    for line in lines:
        if is_skipped_line(line):
            continue
        without_folder = line.replace(str(outdir), OUTDIR_PLACEHOLDER)
        without_time = PHASE_TIME_PATTERN.sub(PHASE_TIME_TEXT, without_folder)
        normalised.append(MODEL_FILE_PATTERN.sub(MODEL_FILE_PLACEHOLDER, without_time))
    return normalised


def differing_log_lines(python_lines: Sequence[str], cpp_lines: Sequence[str]) -> list[str]:
    """The lines only one side has, as a diff ("- " Python, "+ " C++); [] when the logs are equal."""
    return [line for line in difflib.ndiff(list(python_lines), list(cpp_lines)) if line.startswith(("- ", "+ "))]


def compare_logs(python_outdir: Path, cpp_outdir: Path) -> list[str]:
    """The differing lines of the logs of two builds ([] = equal); a missing log is one difference."""
    logs = []
    for outdir in (python_outdir, cpp_outdir):
        path = outdir / LOG_FILE_NAME
        if not path.is_file():
            return [f"log: {path} is missing"]
        # bytes, not read_text: universal newlines would turn the progress bar's carriage returns into lines
        logs.append(normalised_log_lines(path.read_bytes().decode("utf-8"), outdir))
    return differing_log_lines(logs[0], logs[1])
