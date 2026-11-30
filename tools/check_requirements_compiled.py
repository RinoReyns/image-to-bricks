"""Fail when requirements.txt / requirements-dev.txt are not what pip-compile makes of the .in files.

Runs pip-compile on a copy of the files (the committed pins are kept, nothing is upgraded) and compares the result with
the committed .txt files, ignoring the header comment (it records the command and the Python version). Needs network
access to the package index.

The resolution depends on the OS and the Python version, so the check runs only where the files were generated (Linux,
Python 3.12, as their header says); elsewhere it prints a note and passes. CI covers it on Linux with Python 3.12.
`--force` runs it anyway.

    python tools/check_requirements_compiled.py [--force]
"""

import difflib
import platform
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parent.parent
REQUIREMENT_STEMS = ("requirements", "requirements-dev")  # requirements-dev.in constrains itself with requirements.txt
GENERATED_ON: tuple[str, tuple[int, int]] = ("Linux", (3, 12))
FORCE_FLAG = "--force"


def without_header(text: str) -> list[str]:
    """Lines of a compiled file without the header comment lines (those start in the first column)."""
    return [line for line in text.splitlines() if not line.startswith("#")]


def recompile(stem: str) -> list[str]:
    """pip-compile `<stem>.in` in a scratch copy of the requirements files; the lines of the result."""
    with tempfile.TemporaryDirectory() as scratch:
        scratch_dir = Path(scratch)
        for stem_to_copy in REQUIREMENT_STEMS:
            for suffix in (".in", ".txt"):
                shutil.copy(PROJECT_DIR / f"{stem_to_copy}{suffix}", scratch_dir)
        command = [sys.executable, "-m", "piptools", "compile", "--quiet", f"{stem}.in"]
        subprocess.run(command, cwd=scratch_dir, check=True)
        return without_header((scratch_dir / f"{stem}.txt").read_text(encoding="utf-8"))


def describe_differences(stem: str, committed: list[str], recompiled: list[str]) -> str:
    """Unified diff (no context lines) of the committed lines against the pip-compile result."""
    changes = difflib.unified_diff(
        committed, recompiled, f"{stem}.txt (committed)", f"{stem}.txt (pip-compile)", n=0, lineterm=""
    )
    return "\n".join(changes)


def main() -> int:
    """Exit code: 0 when both pairs are up to date (or the check is skipped here), 1 otherwise."""
    runs_here = (platform.system(), sys.version_info[:2]) == GENERATED_ON
    if not runs_here and FORCE_FLAG not in sys.argv[1:]:
        print(f"skipped: only checked on {GENERATED_ON[0]} with Python {GENERATED_ON[1][0]}.{GENERATED_ON[1][1]}")
        return 0
    failed = False
    for stem in REQUIREMENT_STEMS:
        committed = without_header((PROJECT_DIR / f"{stem}.txt").read_text(encoding="utf-8"))
        try:
            recompiled = recompile(stem)
        except subprocess.CalledProcessError as error:
            print(f"{stem}.in: pip-compile failed (exit code {error.returncode}; needs network access)")
            return 1
        if recompiled != committed:
            failed = True
            print(f"{stem}.txt is not up to date with {stem}.in; run: pip-compile {stem}.in\n")
            print(describe_differences(stem, committed, recompiled))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
