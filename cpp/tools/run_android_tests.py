"""Run the C++ test programs of an Android build on the connected device or emulator, with adb.

Pushes every program of cpp/build/<preset>/test_programs (or of the build tree named by --build-dir, such as the one
Gradle makes for cpp/platforms/android with -Pitb.buildTests=true), the NDK's libc++_shared.so and the files the tests
read (from tests/fixtures/public, and the folders cpp/tests/parity_data and assets/fonts) to a folder on the device and
runs the programs there one after another. CTest cannot do this: it runs on the build machine.

Usage, from the project folder, after building the preset (ANDROID_NDK_HOME set, one device or emulator in
`adb devices`):
    python cpp/tools/run_android_tests.py --preset android-x86_64
    python cpp/tools/run_android_tests.py --preset android-x86_64 --build-dir <build tree with test_programs>
Exit code: 0 when every test program passed, 1 when one failed. A missing file or a failed adb command ends the run
with an error message.
"""

import argparse
import os
import sys
from collections.abc import Callable, Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path

from console_command import run_in_console

DEFAULT_CPP_DIR = Path(__file__).resolve().parent.parent
DEFAULT_DATA_DIR = DEFAULT_CPP_DIR.parent / "tests" / "fixtures" / "public"
# Files of the test data folder that only the Python tests read (the C++ tests never open them): not pushed.
PYTHON_ONLY_SUFFIXES = (".py", ".expected_environment.json", ".expected_fingerprint.txt")
TEST_PROGRAM_FOLDER = "test_programs"  # ITB_TEST_PROGRAM_DIR of cpp/tests/CMakeLists.txt
PARITY_DATA_FOLDER = Path("tests/parity_data")  # relative to cpp/: the stage fixtures, one folder per case
FONT_FOLDER = Path("assets/fonts")  # relative to the project folder (above cpp/): the font the pictures are drawn with
CXX_RUNTIME_NAME = "libc++_shared.so"  # the presets use ANDROID_STL=c++_shared
DEVICE_TEST_DIR = "/data/local/tmp/itb_tests"  # a folder the adb shell may write to and run programs from
DEVICE_DATA_DIR = f"{DEVICE_TEST_DIR}/data"  # ITB_TEST_DATA_DIR of the android presets
DEVICE_PARITY_DATA_DIR = f"{DEVICE_TEST_DIR}/{PARITY_DATA_FOLDER.name}"  # ITB_PARITY_DATA_DIR of the android presets
DEVICE_FONT_DIR = f"{DEVICE_TEST_DIR}/{FONT_FOLDER.name}"  # ITB_FONT_DIR of the android presets
NDK_ENVIRONMENT_VARIABLE = "ANDROID_NDK_HOME"  # the presets read the same variable
# preset -> the NDK's name of its target architecture (the folder of libc++_shared.so)
NDK_TRIPLE_BY_PRESET: Mapping[str, str] = {
    "android-arm64": "aarch64-linux-android",
    "android-x86_64": "x86_64-linux-android",
}

CommandRunner = Callable[[Sequence[str]], int]
"""Runs one command and returns its exit code."""


class AndroidTestError(Exception):
    """The tests could not be run (as opposed to a test that ran and failed)."""


@dataclass(frozen=True)
class TestFiles:
    """The files of one build that go to the device."""

    cxx_runtime: Path
    test_programs: tuple[Path, ...]
    test_data: tuple[Path, ...]
    parity_data_dir: Path
    font_dir: Path


def find_cxx_runtime(ndk_dir: Path, preset: str) -> Path:
    """The libc++_shared.so of the NDK in ndk_dir for the architecture of the preset."""
    triple = NDK_TRIPLE_BY_PRESET[preset]
    # The folder after prebuilt/ is named after the build machine (linux-x86_64, windows-x86_64, ...).
    pattern = f"toolchains/llvm/prebuilt/*/sysroot/usr/lib/{triple}/{CXX_RUNTIME_NAME}"
    matches = sorted(ndk_dir.glob(pattern))
    if not matches:
        raise AndroidTestError(f"{ndk_dir}: no {pattern}; is {NDK_ENVIRONMENT_VARIABLE} an Android NDK?")
    return matches[0]


def find_test_programs(build_dir: Path) -> tuple[Path, ...]:
    """The test programs of the build tree build_dir, sorted by name; never empty."""
    program_dir = build_dir / TEST_PROGRAM_FOLDER
    programs = tuple(sorted(path for path in program_dir.glob("*") if path.is_file()))
    if not programs:
        raise AndroidTestError(f"{program_dir}: no test programs; build the preset first")
    return programs


def find_test_data(data_dir: Path) -> tuple[Path, ...]:
    """The files of data_dir that go to the device: every file but the ones only Python reads, so a new test file
    needs no list."""
    data_files = tuple(
        file_path
        for file_path in sorted(data_dir.glob("*"))
        if file_path.is_file() and not file_path.name.endswith(PYTHON_ONLY_SUFFIXES)
    )
    if not any(file_path.suffix == ".glb" for file_path in data_files):
        raise AndroidTestError(f"{data_dir}: test data folder not found or without model files")
    return data_files


def find_parity_data(cpp_dir: Path) -> Path:
    """The folder of the parity fixtures in cpp_dir; it has to hold stage files."""
    parity_data_dir = cpp_dir / PARITY_DATA_FOLDER
    if not any(parity_data_dir.glob("*/*.json")):
        raise AndroidTestError(f"{parity_data_dir}: no parity fixtures found")
    return parity_data_dir


def find_font_dir(cpp_dir: Path) -> Path:
    """The folder of the font files of the project that holds cpp_dir; it has to hold a TrueType file."""
    font_dir = cpp_dir.parent / FONT_FOLDER
    if not any(font_dir.glob("*.ttf")):
        raise AndroidTestError(f"{font_dir}: no font file found")
    return font_dir


def run_adb(run_command: CommandRunner, *adb_arguments: str) -> None:
    """Run one adb command that has to succeed."""
    command = ["adb", *adb_arguments]
    exit_code = run_command(command)
    if exit_code != 0:
        raise AndroidTestError(f"'{' '.join(command)}' failed with exit code {exit_code}")


def push_test_files(files: TestFiles, run_command: CommandRunner) -> None:
    """Replace the test folder on the device with the files of this build."""
    run_adb(run_command, "shell", f"rm -rf {DEVICE_TEST_DIR} && mkdir -p {DEVICE_DATA_DIR}")
    for file_path in (files.cxx_runtime, *files.test_programs):
        run_adb(run_command, "push", str(file_path), f"{DEVICE_TEST_DIR}/{file_path.name}")
    for file_path in files.test_data:
        run_adb(run_command, "push", str(file_path), f"{DEVICE_DATA_DIR}/{file_path.name}")
    # A folder pushed into an existing folder keeps its name: this creates DEVICE_PARITY_DATA_DIR.
    run_adb(run_command, "push", str(files.parity_data_dir), DEVICE_TEST_DIR)
    run_adb(run_command, "push", str(files.font_dir), DEVICE_TEST_DIR)


def run_test_programs(program_names: Sequence[str], run_command: CommandRunner) -> list[str]:
    """Run each pushed program on the device; returns the names of the programs that failed."""
    failed_names: list[str] = []
    for name in program_names:
        # A file pushed from Windows arrives without the right to execute it.
        script = f"cd {DEVICE_TEST_DIR} && chmod 755 {name} && LD_LIBRARY_PATH={DEVICE_TEST_DIR} ./{name}"
        # adb shell returns the exit code of the program (Android 7 and later).
        if run_command(["adb", "shell", script]) != 0:
            failed_names.append(name)
    return failed_names


def run_command_in_console(command: Sequence[str]) -> int:
    """Run a command with its output on the console; returns its exit code."""
    return run_in_console(
        command, lambda message: AndroidTestError(f"{message}: put the Android platform-tools on PATH")
    )


def main(arguments: Sequence[str] | None = None, run_command: CommandRunner = run_command_in_console) -> int:
    """Run the tests of one Android build on the device; returns the exit code (0 passed, 1 failed)."""
    parser = argparse.ArgumentParser(description="Run the C++ tests of an Android build with adb.")
    parser.add_argument("--preset", required=True, choices=sorted(NDK_TRIPLE_BY_PRESET), help="the preset built")
    parser.add_argument(
        "--build-dir", type=Path, default=None, help="build tree that holds test_programs (default: cpp/build/<preset>)"
    )
    parser.add_argument("--cpp-dir", type=Path, default=DEFAULT_CPP_DIR, help="C++ folder (default: cpp/)")
    parser.add_argument(
        "--data-dir", type=Path, default=DEFAULT_DATA_DIR, help="test data (default: tests/fixtures/public)"
    )
    options = parser.parse_args(arguments)
    ndk_text = os.environ.get(NDK_ENVIRONMENT_VARIABLE, "")
    if not ndk_text:
        parser.error(f"set the environment variable {NDK_ENVIRONMENT_VARIABLE} to the folder of the Android NDK")
    try:
        files = TestFiles(
            cxx_runtime=find_cxx_runtime(Path(ndk_text), options.preset),
            test_programs=find_test_programs(options.build_dir or options.cpp_dir / "build" / options.preset),
            test_data=find_test_data(options.data_dir),
            parity_data_dir=find_parity_data(options.cpp_dir),
            font_dir=find_font_dir(options.cpp_dir),
        )
        push_test_files(files, run_command)
        failed_names = run_test_programs([path.name for path in files.test_programs], run_command)
    except AndroidTestError as error:
        parser.exit(1, f"error: {error}\n")
    print(f"android tests: {len(files.test_programs)} program(s) run, {len(failed_names)} failed")
    for name in failed_names:
        print(f"FAILED {name}")
    return 1 if failed_names else 0


if __name__ == "__main__":
    sys.exit(main())
