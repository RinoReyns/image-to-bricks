"""Run the C++ test programs of the iOS simulator build on a simulated iPhone, with xcrun simctl.

Picks an iPhone of the newest installed iOS simulator runtime, boots it if needed and runs every program of
cpp/build/ios-simulator/test_programs/Release on it, several at a time (--jobs, 4 by default; one `simctl spawn` takes
seconds to start), with the output of each program printed in name order. The simulator shares the file system of the
Mac, so nothing is copied. CTest cannot do this: it runs on the build machine.

Usage, from the project folder on a Mac with Xcode, after building the preset ios-simulator:
    python3 cpp/tools/run_ios_simulator_tests.py
    python3 cpp/tools/run_ios_simulator_tests.py --boot-only
        starts booting the same phone and returns at once (no build needed): CI runs it before the build, so the
        phone is ready when the tests start; the run above then finds it booted.
Exit code: 0 when every test program passed, 1 when one failed. A missing file, no usable simulator or a failed simctl
command ends the run with an error message. The simulator stays booted.
"""

import argparse
import json
import subprocess
import sys
from collections.abc import Callable, Sequence
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

DEFAULT_CPP_DIR = Path(__file__).resolve().parent.parent
# The preset's build tree, ITB_TEST_PROGRAM_DIR of cpp/tests/CMakeLists.txt and Xcode's folder of the configuration.
TEST_PROGRAM_DIR = Path("build/ios-simulator/test_programs/Release")
IOS_RUNTIME_PREFIX = "com.apple.CoreSimulator.SimRuntime.iOS-"  # followed by the version, such as 26-5
PHONE_NAME_PREFIX = "iPhone"

CommandRunner = Callable[[Sequence[str]], int]
"""Runs one command with its output on the console and returns its exit code."""

CapturingRunner = Callable[[Sequence[str]], tuple[int, str]]
"""Runs one command and returns its exit code and what it printed (stdout and stderr together)."""

DEFAULT_JOBS = 4  # test programs run at the same time (a GitHub macOS runner has 4 cores)

OutputReader = Callable[[Sequence[str]], str]
"""Runs one command that has to succeed and returns what it printed to stdout."""


class SimulatorTestError(Exception):
    """The tests could not be run (as opposed to a test that ran and failed)."""


@dataclass(frozen=True)
class SimulatorDevice:
    """One simulated phone, as simctl lists it."""

    udid: str
    name: str
    ios_version: tuple[int, ...]


def find_test_programs(program_dir: Path) -> tuple[Path, ...]:
    """The test programs in program_dir as absolute paths, sorted by name; never empty."""
    programs = tuple(sorted(path.resolve() for path in program_dir.glob("*") if path.is_file()))
    if not programs:
        raise SimulatorTestError(f"{program_dir}: no test programs; build the preset ios-simulator first")
    return programs


def parse_phones(device_list_json: str) -> list[SimulatorDevice]:
    """The iPhones in the output of `simctl list devices available --json`."""
    try:
        devices_by_runtime = json.loads(device_list_json)["devices"]
        return [
            SimulatorDevice(
                udid=device["udid"],
                name=device["name"],
                ios_version=tuple(int(part) for part in runtime.removeprefix(IOS_RUNTIME_PREFIX).split("-")),
            )
            for runtime, devices in devices_by_runtime.items()
            if runtime.startswith(IOS_RUNTIME_PREFIX)
            for device in devices
            if device["name"].startswith(PHONE_NAME_PREFIX)
        ]
    except (ValueError, KeyError, TypeError, AttributeError) as error:
        raise SimulatorTestError(f"unexpected device list from simctl: {error!r}") from error


def choose_phone(phones: Sequence[SimulatorDevice]) -> SimulatorDevice:
    """The phone with the newest iOS; among those the first by name, so every run on one machine picks the same."""
    if not phones:
        raise SimulatorTestError("no available iPhone simulator; see `xcrun simctl list devices available`")
    newest_version = max(phone.ios_version for phone in phones)
    return min((phone for phone in phones if phone.ios_version == newest_version), key=lambda phone: phone.name)


def boot_phone(phone: SimulatorDevice, run_command: CommandRunner) -> None:
    """Boot the simulator unless it runs already, and wait until it is ready."""
    command = ["xcrun", "simctl", "bootstatus", phone.udid, "-b"]
    exit_code = run_command(command)
    if exit_code != 0:
        raise SimulatorTestError(f"'{' '.join(command)}' failed with exit code {exit_code}")


def start_booting(phone: SimulatorDevice, run_command: CommandRunner) -> None:
    """Start booting the simulator and return at once; boot_phone waits for it later."""
    command = ["xcrun", "simctl", "boot", phone.udid]
    exit_code = run_command(command)
    if exit_code != 0:
        raise SimulatorTestError(f"'{' '.join(command)}' failed with exit code {exit_code}")


def run_test_programs(
    programs: Sequence[Path], phone: SimulatorDevice, run_captured: CapturingRunner, jobs: int = DEFAULT_JOBS
) -> list[str]:
    """Run the programs on the booted phone, `jobs` at a time; prints each program's output in the order of
    `programs` once it and the programs before it have finished; returns the names of the programs that failed."""
    # simctl spawn ends with the exit code of the program it started.
    commands = [["xcrun", "simctl", "spawn", phone.udid, str(program)] for program in programs]
    failed_names: list[str] = []
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for program, (exit_code, output) in zip(programs, pool.map(run_captured, commands), strict=True):
            sys.stdout.write(output)
            sys.stdout.flush()
            if exit_code:
                failed_names.append(program.name)
    return failed_names


def run_command_captured(command: Sequence[str]) -> tuple[int, str]:
    """Run a command; returns its exit code and its stdout and stderr together."""
    try:
        done = subprocess.run(command, check=False, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    except FileNotFoundError as error:
        raise SimulatorTestError(f"'{command[0]}' not found: run this on a Mac with Xcode") from error
    return done.returncode, done.stdout


def run_command_in_console(command: Sequence[str]) -> int:
    """Run a command with its output on the console; returns its exit code."""
    sys.stdout.flush()  # keeps our lines and the command's lines in order in a CI log
    try:
        return subprocess.run(command, check=False).returncode
    except FileNotFoundError as error:
        raise SimulatorTestError(f"'{command[0]}' not found: run this on a Mac with Xcode") from error


def read_command_output(command: Sequence[str]) -> str:
    """Run a command that has to succeed and return its stdout; its stderr goes to the console."""
    try:
        return subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True).stdout
    except FileNotFoundError as error:
        raise SimulatorTestError(f"'{command[0]}' not found: run this on a Mac with Xcode") from error
    except subprocess.CalledProcessError as error:
        raise SimulatorTestError(f"'{' '.join(command)}' failed with exit code {error.returncode}") from error


def chosen_phone(read_output: OutputReader) -> SimulatorDevice:
    """The phone the tests run on, as simctl lists the available ones."""
    return choose_phone(parse_phones(read_output(["xcrun", "simctl", "list", "devices", "available", "--json"])))


def main(
    arguments: Sequence[str] | None = None,
    run_command: CommandRunner = run_command_in_console,
    read_output: OutputReader = read_command_output,
    run_captured: CapturingRunner = run_command_captured,
) -> int:
    """Run the tests of the simulator build; returns the exit code (0 passed, 1 failed)."""
    parser = argparse.ArgumentParser(description="Run the C++ tests of the iOS simulator build with simctl.")
    parser.add_argument("--cpp-dir", type=Path, default=DEFAULT_CPP_DIR, help="C++ folder (default: cpp/)")
    parser.add_argument("--jobs", type=int, default=DEFAULT_JOBS, help="test programs to run at the same time")
    parser.add_argument("--boot-only", action="store_true", help="only start booting the phone, run no test")
    options = parser.parse_args(arguments)
    try:
        if options.boot_only:
            phone = chosen_phone(read_output)
            start_booting(phone, run_command)
            print(f"simulator: {phone.name}, iOS {'.'.join(map(str, phone.ios_version))} ({phone.udid}) is booting")
            return 0
        programs = find_test_programs(options.cpp_dir / TEST_PROGRAM_DIR)
        phone = chosen_phone(read_output)
        print(f"simulator: {phone.name}, iOS {'.'.join(map(str, phone.ios_version))} ({phone.udid})")
        boot_phone(phone, run_command)
        failed_names = run_test_programs(programs, phone, run_captured, options.jobs)
    except SimulatorTestError as error:
        parser.exit(1, f"error: {error}\n")
    print(f"ios simulator tests: {len(programs)} program(s) run, {len(failed_names)} failed")
    for name in failed_names:
        print(f"FAILED {name}")
    return 1 if failed_names else 0


if __name__ == "__main__":
    sys.exit(main())
