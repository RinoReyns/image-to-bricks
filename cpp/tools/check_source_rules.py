"""Source rules of the C++ port that neither the compiler nor clang-tidy checks (docs/cpp_port/PLAN.md 5.5).

Fails on:
- a C++, CMake or Python file under cpp/ with more than 600 lines;
- a NOLINT comment without check names and a reason (write `// NOLINT(check-name): reason`);
- std::rand, std::srand or a std::*_distribution in C++ code (their numbers differ between standard libraries);
- unordered containers in cpp/src, cpp/include or cpp/apps (their iteration order must never reach the output),
  unless the file is listed with a reason in ALLOWED_UNORDERED_FILES;
- -ffast-math, -Ofast or /fp:fast in C++ code, CMake files or presets (PLAN.md 4.4).

Usage, from the project folder:
    python cpp/tools/check_source_rules.py
Exit code: 0 when every rule holds, 1 when there are findings (one `file:line: message` each).
"""

import argparse
import re
import sys
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path, PurePosixPath

MAX_FILE_LINES = 600  # longest allowed source file, in lines
DEFAULT_CPP_DIR = Path(__file__).resolve().parent.parent
CPP_SUFFIXES = frozenset({".cpp", ".hpp", ".cc", ".h"})
CMAKE_SUFFIX = ".cmake"
CMAKE_LISTS_NAME = "CMakeLists.txt"
CMAKE_PRESETS_NAME = "CMakePresets.json"
PYTHON_SUFFIX = ".py"
SKIPPED_FOLDERS = frozenset(  # relative to cpp/: not our sources
    {"build", "third_party", "tests/parity_data", "platforms/android/app/build", "platforms/android/library/build"}
)
SKIPPED_FOLDER_NAMES = frozenset({"__pycache__", ".cache", ".cxx", ".gradle"})  # caches and Gradle / CMake work folders
OUTPUT_CODE_FOLDERS = frozenset({"src", "include", "apps"})  # top folders of cpp/ whose code produces the output
# Files that may use unordered containers: path relative to cpp/ -> why their iteration order cannot reach the output.
# A new entry is a new check exception and needs the user's yes (PLAN.md 5.6).
ALLOWED_UNORDERED_FILES: Mapping[str, str] = {}

NOLINT_MARKER = re.compile(r"NOLINT(?:NEXTLINE|BEGIN|END)?")
NOLINT_WITH_REASON = re.compile(r"NOLINT(?:NEXTLINE|BEGIN|END)?\([\w.-]+(?:, ?[\w.-]+)*\): \S")
NOLINT_MESSAGE = "NOLINT needs the check names and a reason: // NOLINT(check-name): reason"


@dataclass(frozen=True)
class BannedPattern:
    """Text that must not appear on a line, and the message that says why."""

    pattern: re.Pattern[str]
    message: str


FAST_MATH_BAN = BannedPattern(
    re.compile(r"-ffast-math|-Ofast\b|/fp:fast"),
    "fast floating-point flags change results between platforms (PLAN.md 4.4)",
)
STANDARD_RANDOM_BAN = BannedPattern(
    re.compile(r"\bstd::s?rand\b|\bstd::\w+_distribution\b"),
    "standard random numbers differ between platforms: use the replicas of src/numeric/random (PLAN.md 4.5)",
)
UNORDERED_CONTAINER_BAN = BannedPattern(
    re.compile(r"\bunordered_(?:multi)?(?:map|set)\b"),
    "unordered iteration order must not reach the output: use a vector or std::map, "
    "or list the file with a reason in ALLOWED_UNORDERED_FILES",
)


@dataclass(frozen=True)
class Finding:
    """One broken rule: file (relative to cpp/), line number (from 1) and what is wrong."""

    file_path: str
    line_number: int
    message: str

    def __str__(self) -> str:
        return f"{self.file_path}:{self.line_number}: {self.message}"


def is_cpp_file(file_path: PurePosixPath) -> bool:
    """True for a C++ source or header."""
    return file_path.suffix in CPP_SUFFIXES


def is_cmake_file(file_path: PurePosixPath) -> bool:
    """True for a CMakeLists.txt or a .cmake module."""
    return file_path.name == CMAKE_LISTS_NAME or file_path.suffix == CMAKE_SUFFIX


def is_checked_file(file_path: PurePosixPath) -> bool:
    """True when at least one rule applies to the file."""
    return (
        is_cpp_file(file_path)
        or is_cmake_file(file_path)
        or file_path.name == CMAKE_PRESETS_NAME
        or file_path.suffix == PYTHON_SUFFIX
    )


def has_line_limit(file_path: PurePosixPath) -> bool:
    """True for the source files that must stay within MAX_FILE_LINES."""
    return is_cpp_file(file_path) or is_cmake_file(file_path) or file_path.suffix == PYTHON_SUFFIX


def find_banned_patterns(file_path: PurePosixPath, unordered_allowed: Mapping[str, str]) -> list[BannedPattern]:
    """The patterns that must not appear in this file (path relative to cpp/)."""
    banned: list[BannedPattern] = []
    if is_cpp_file(file_path) or is_cmake_file(file_path) or file_path.name == CMAKE_PRESETS_NAME:
        banned.append(FAST_MATH_BAN)
    if is_cpp_file(file_path):
        banned.append(STANDARD_RANDOM_BAN)
        if file_path.parts[0] in OUTPUT_CODE_FOLDERS and file_path.as_posix() not in unordered_allowed:
            banned.append(UNORDERED_CONTAINER_BAN)
    return banned


def has_unexplained_nolint(line: str) -> bool:
    """True when a NOLINT marker on the line lacks its check names or its reason."""
    return any(NOLINT_WITH_REASON.match(line, marker.start()) is None for marker in NOLINT_MARKER.finditer(line))


def check_file(file_path: PurePosixPath, lines: Sequence[str], unordered_allowed: Mapping[str, str]) -> list[Finding]:
    """Every broken rule of one file, given its path relative to cpp/ and its lines."""
    name = file_path.as_posix()
    findings: list[Finding] = []
    if has_line_limit(file_path) and len(lines) > MAX_FILE_LINES:
        findings.append(Finding(name, len(lines), f"file has {len(lines)} lines, the limit is {MAX_FILE_LINES}"))
    banned = find_banned_patterns(file_path, unordered_allowed)
    for line_number, line in enumerate(lines, start=1):
        findings.extend(Finding(name, line_number, ban.message) for ban in banned if ban.pattern.search(line))
        if is_cpp_file(file_path) and has_unexplained_nolint(line):
            findings.append(Finding(name, line_number, NOLINT_MESSAGE))
    return findings


def find_source_files(cpp_dir: Path) -> list[PurePosixPath]:
    """Our own files under cpp_dir that have rules, relative to it and sorted; skipped folders are not entered."""
    source_files: list[PurePosixPath] = []
    for folder, subfolder_names, file_names in cpp_dir.walk():
        relative_folder = PurePosixPath(folder.relative_to(cpp_dir).as_posix())
        subfolder_names[:] = [
            name
            for name in subfolder_names
            if name not in SKIPPED_FOLDER_NAMES and (relative_folder / name).as_posix() not in SKIPPED_FOLDERS
        ]
        source_files.extend(relative_folder / name for name in file_names if is_checked_file(PurePosixPath(name)))
    return sorted(source_files)


def check_tree(cpp_dir: Path, unordered_allowed: Mapping[str, str]) -> list[Finding]:
    """Every broken rule in the C++ folder cpp_dir, ordered by file and line."""
    findings: list[Finding] = []
    for file_path in find_source_files(cpp_dir):
        lines = (cpp_dir / file_path).read_text(encoding="utf-8").splitlines()
        findings.extend(check_file(file_path, lines, unordered_allowed))
    return findings


def main(arguments: Sequence[str] | None = None) -> int:
    """Check a C++ folder and print the findings; returns the exit code (0 clean, 1 findings)."""
    parser = argparse.ArgumentParser(description="Check the source rules of the C++ port.")
    parser.add_argument("--cpp-dir", type=Path, default=DEFAULT_CPP_DIR, help="C++ folder to check (default: cpp/)")
    cpp_dir: Path = parser.parse_args(arguments).cpp_dir
    if not cpp_dir.is_dir() or not find_source_files(cpp_dir):
        parser.error(f"--cpp-dir {cpp_dir}: not a folder with C++, CMake or Python files")
    findings = check_tree(cpp_dir, ALLOWED_UNORDERED_FILES)
    for finding in findings:
        print(finding)
    print(f"source rules: {len(find_source_files(cpp_dir))} files checked, {len(findings)} finding(s)")
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
