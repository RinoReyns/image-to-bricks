"""cpp/tools/run_ios_simulator_tests.py: which simulator is picked, what runs on it and how failures are reported, on a
synthetic build tree, with a fake simctl."""

import contextlib
import io
import json
import os
import sys
import threading
from collections.abc import Sequence
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

import run_ios_simulator_tests

RUNTIME_PREFIX = "com.apple.CoreSimulator.SimRuntime."
DEVICE_LIST = {
    "devices": {
        f"{RUNTIME_PREFIX}iOS-26-5": [
            {"udid": "NEW-PRO", "name": "iPhone 17 Pro"},
            {"udid": "NEW-PAD", "name": "iPad (A16)"},
            {"udid": "NEW-PHONE", "name": "iPhone 17"},
        ],
        f"{RUNTIME_PREFIX}iOS-26-10": [],
        f"{RUNTIME_PREFIX}iOS-26-2": [{"udid": "OLD-PHONE", "name": "iPhone 16e"}],
        f"{RUNTIME_PREFIX}watchOS-27-0": [{"udid": "WATCH", "name": "iPhone lookalike watch"}],
    }
}


class FakeSimctl:
    """Records every command; a command containing failing_text ends with exit code 1."""

    def __init__(self, failing_text: str = "", device_list: str = json.dumps(DEVICE_LIST)) -> None:
        self.commands: list[list[str]] = []
        self.failing_text = failing_text
        self.device_list = device_list

    def run(self, command: Sequence[str]) -> int:
        """Record the command; returns its pretended exit code."""
        self.commands.append(list(command))
        return int(bool(self.failing_text) and self.failing_text in " ".join(command))

    def capture(self, command: Sequence[str]) -> tuple[int, str]:
        """Like run, for a program run in parallel: the exit code and a pretended output line."""
        return self.run(command), f"output of {Path(command[-1]).name}\n"

    def read(self, command: Sequence[str]) -> str:
        """Record the command; returns the pretended device list."""
        self.commands.append(list(command))
        return self.device_list


def make_cpp_dir(program_names: Sequence[str]) -> Path:
    """New synthetic cpp/ folder with the given test programs built for the simulator."""
    cpp_dir = Path(support.make_temp_dir("ios_tests")) / "cpp"
    program_dir = cpp_dir / "build/ios-simulator/test_programs/Release"
    program_dir.mkdir(parents=True)
    for name in program_names:
        (program_dir / name).write_bytes(b"")
    return cpp_dir


def run_main(cpp_dir: Path, simctl: FakeSimctl, *extra_arguments: str) -> tuple[int, str]:
    """Exit code and printed text (stdout and stderr) of one run."""
    printed = io.StringIO()
    try:
        with contextlib.redirect_stdout(printed), contextlib.redirect_stderr(printed):
            exit_code = run_ios_simulator_tests.main(
                ["--cpp-dir", str(cpp_dir), *extra_arguments], simctl.run, simctl.read, simctl.capture
            )
    except SystemExit as exit_request:
        exit_code = int(str(exit_request.code))
    return exit_code, printed.getvalue()


def spawned_programs(simctl: FakeSimctl) -> list[Path]:
    """The programs started, by name (they start in parallel, so not in a fixed order)."""
    return sorted(Path(command[4]) for command in simctl.commands if command[2] == "spawn")


def test_an_iphone_of_the_newest_ios_is_booted_and_runs_every_program() -> None:
    cpp_dir = make_cpp_dir(["itb_b_tests", "itb_a_tests"])
    simctl = FakeSimctl()
    exit_code, printed = run_main(cpp_dir, simctl)
    assert exit_code == 0, printed
    assert simctl.commands[1] == ["xcrun", "simctl", "bootstatus", "NEW-PHONE", "-b"], simctl.commands
    assert sorted(command[3] for command in simctl.commands[2:]) == ["NEW-PHONE", "NEW-PHONE"], simctl.commands
    programs = spawned_programs(simctl)
    assert [path.name for path in programs] == ["itb_a_tests", "itb_b_tests"], programs
    assert all(path.is_absolute() for path in programs), programs
    assert "iPhone 17, iOS 26.5" in printed and "2 program(s) run, 0 failed" in printed, printed


def test_programs_run_in_parallel_but_their_output_is_printed_in_name_order() -> None:
    names = [f"itb_{letter}_tests" for letter in "dcba"]
    started = threading.Barrier(len(names), timeout=10)  # every program must be running before one may finish

    def capture(command: Sequence[str]) -> tuple[int, str]:
        started.wait()
        return 0, f"output of {Path(command[-1]).name}\n"

    printed = io.StringIO()
    with contextlib.redirect_stdout(printed):
        failed = run_ios_simulator_tests.run_test_programs(
            [Path(name) for name in sorted(names)],
            run_ios_simulator_tests.SimulatorDevice("U", "iPhone", (26,)),
            capture,
            len(names),
        )
    assert failed == [] and printed.getvalue() == "".join(f"output of itb_{letter}_tests\n" for letter in "abcd")


def test_boot_only_starts_the_same_phone_without_a_build_and_runs_no_test() -> None:
    simctl = FakeSimctl()
    exit_code, printed = run_main(make_cpp_dir([]), simctl, "--boot-only")  # no test programs are built yet
    assert exit_code == 0, printed
    assert simctl.commands[1:] == [["xcrun", "simctl", "boot", "NEW-PHONE"]], simctl.commands
    assert "iPhone 17, iOS 26.5" in printed and "is booting" in printed, printed
    failing = FakeSimctl(failing_text="simctl boot")
    exit_code, printed = run_main(make_cpp_dir([]), failing, "--boot-only")
    assert exit_code == 1 and "failed with exit code 1" in printed, printed


def test_ios_versions_are_compared_as_numbers() -> None:
    phones = run_ios_simulator_tests.parse_phones(
        json.dumps(
            {
                "devices": {
                    f"{RUNTIME_PREFIX}iOS-26-9": [{"udid": "NINE", "name": "iPhone 17"}],
                    f"{RUNTIME_PREFIX}iOS-26-10": [{"udid": "TEN", "name": "iPhone 17"}],
                }
            }
        )
    )
    assert run_ios_simulator_tests.choose_phone(phones).udid == "TEN", phones


def test_a_failing_program_fails_the_run_and_the_others_still_run() -> None:
    cpp_dir = make_cpp_dir(["itb_a_tests", "itb_b_tests"])
    simctl = FakeSimctl(failing_text="itb_a_tests")
    exit_code, printed = run_main(cpp_dir, simctl)
    assert exit_code == 1, printed
    assert [path.name for path in spawned_programs(simctl)] == ["itb_a_tests", "itb_b_tests"], simctl.commands
    assert "FAILED itb_a_tests" in printed and "FAILED itb_b_tests" not in printed, printed


def test_a_failed_boot_stops_before_any_test_runs() -> None:
    simctl = FakeSimctl(failing_text="bootstatus")
    exit_code, printed = run_main(make_cpp_dir(["itb_a_tests"]), simctl)
    assert exit_code == 1 and "failed with exit code 1" in printed, printed
    assert not spawned_programs(simctl), simctl.commands


def test_a_build_without_test_programs_is_rejected_instead_of_passing() -> None:
    simctl = FakeSimctl()
    exit_code, printed = run_main(make_cpp_dir([]), simctl)
    assert exit_code == 1 and "no test programs" in printed, printed
    assert not simctl.commands, simctl.commands


def test_a_machine_without_an_iphone_simulator_is_reported() -> None:
    simctl = FakeSimctl(device_list=json.dumps({"devices": {}}))
    exit_code, printed = run_main(make_cpp_dir(["itb_a_tests"]), simctl)
    assert exit_code == 1 and "no available iPhone simulator" in printed, printed


def test_an_unreadable_device_list_is_reported() -> None:
    simctl = FakeSimctl(device_list="not json")
    exit_code, printed = run_main(make_cpp_dir(["itb_a_tests"]), simctl)
    assert exit_code == 1 and "unexpected device list" in printed, printed


def test_the_real_runners_report_exit_codes_and_missing_programs() -> None:
    assert run_ios_simulator_tests.run_command_in_console([sys.executable, "-c", "raise SystemExit(3)"]) == 3
    assert run_ios_simulator_tests.read_command_output([sys.executable, "-c", "print('out')"]) == "out\n"
    both_streams = "import sys; print('out'); print('err', file=sys.stderr); raise SystemExit(2)"
    captured = run_ios_simulator_tests.run_command_captured([sys.executable, "-c", both_streams])
    assert captured[0] == 2 and sorted(captured[1].split()) == ["err", "out"], captured
    failing_calls = (
        (run_ios_simulator_tests.run_command_in_console, ["itb-no-such-program"], "Mac with Xcode"),
        (run_ios_simulator_tests.read_command_output, ["itb-no-such-program"], "Mac with Xcode"),
        (run_ios_simulator_tests.run_command_captured, ["itb-no-such-program"], "Mac with Xcode"),
        (run_ios_simulator_tests.read_command_output, [sys.executable, "-c", "raise SystemExit(3)"], "exit code 3"),
    )
    for call, command, expected_text in failing_calls:
        try:
            call(command)
        except run_ios_simulator_tests.SimulatorTestError as error:
            assert expected_text in str(error), error
        else:
            raise AssertionError(f"{command} did not raise")


if __name__ == "__main__":
    support.run_tests(globals())
