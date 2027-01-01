"""cpp/tools/run_android_tests.py: which files go to the device and how failures are reported, on a synthetic NDK and
build tree, with a fake adb."""

import contextlib
import io
import json
import os
import shutil
import sys
from collections.abc import Sequence
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

import run_android_tests

PRESET = "android-x86_64"


class FakeAdb:
    """Records every command; a command containing failing_text ends with exit code 1."""

    def __init__(self, failing_text: str = "") -> None:
        self.commands: list[list[str]] = []
        self.failing_text = failing_text

    def __call__(self, command: Sequence[str]) -> int:
        """Record the command; returns its pretended exit code."""
        self.commands.append(list(command))
        return int(bool(self.failing_text) and self.failing_text in " ".join(command))


def write_file(file_path: Path) -> None:
    file_path.parent.mkdir(parents=True, exist_ok=True)
    file_path.write_bytes(b"")


def make_android_tree(program_names: Sequence[str]) -> tuple[Path, Path]:
    """New synthetic (NDK folder, cpp/ folder) with the given test programs built for PRESET."""
    root = Path(support.make_temp_dir("android_tests"))
    ndk_dir, cpp_dir = root / "ndk", root / "cpp"
    sysroot_lib = ndk_dir / "toolchains/llvm/prebuilt/windows-x86_64/sysroot/usr/lib"
    write_file(sysroot_lib / "x86_64-linux-android" / "libc++_shared.so")
    write_file(sysroot_lib / "aarch64-linux-android" / "libc++_shared.so")
    write_file(cpp_dir / "tests" / "parity_data" / "robot" / "add_base.json")
    write_file(cpp_dir.parent / "assets" / "fonts" / "DejaVuSans.ttf")
    for name in program_names:
        write_file(cpp_dir / "build" / PRESET / "test_programs" / name)
    return ndk_dir, cpp_dir


def run_main(
    ndk_text: str, cpp_dir: Path, adb: FakeAdb, data_dir: Path | None = None, build_dir: Path | None = None
) -> tuple[int, str]:
    """Exit code and printed text (stdout and stderr) of one run with ANDROID_NDK_HOME = ndk_text."""
    previous_ndk_text = os.environ.get("ANDROID_NDK_HOME")
    os.environ["ANDROID_NDK_HOME"] = ndk_text
    printed = io.StringIO()
    try:
        with contextlib.redirect_stdout(printed), contextlib.redirect_stderr(printed):
            arguments = ["--preset", PRESET, "--cpp-dir", str(cpp_dir)]
            if data_dir is not None:
                arguments += ["--data-dir", str(data_dir)]
            if build_dir is not None:
                arguments += ["--build-dir", str(build_dir)]
            exit_code = run_android_tests.main(arguments, adb)
    except SystemExit as exit_request:
        exit_code = int(str(exit_request.code))
    finally:
        if previous_ndk_text is None:
            del os.environ["ANDROID_NDK_HOME"]
        else:
            os.environ["ANDROID_NDK_HOME"] = previous_ndk_text
    return exit_code, printed.getvalue()


def test_the_runtime_every_program_and_the_test_data_are_pushed_then_the_programs_run() -> None:
    ndk_dir, cpp_dir = make_android_tree(["itb_b_tests", "itb_a_tests"])
    adb = FakeAdb()
    exit_code, printed = run_main(str(ndk_dir), cpp_dir, adb)
    assert exit_code == 0, printed
    pushed = [Path(command[2]) for command in adb.commands if command[1] == "push"]
    data_names = [path.name for path in run_android_tests.find_test_data(run_android_tests.DEFAULT_DATA_DIR)]
    expected_names = ["libc++_shared.so", "itb_a_tests", "itb_b_tests", *data_names]
    assert [path.name for path in pushed] == [*expected_names, "parity_data", "fonts"], pushed
    assert {"robot.glb", "stock.csv", "golden_cases.json", "bear.expected_inventory.csv"} <= set(data_names), data_names
    assert not [name for name in data_names if name.endswith(run_android_tests.PYTHON_ONLY_SUFFIXES)], data_names
    for offset, name in enumerate(data_names, start=-4 - len(data_names)):
        assert adb.commands[offset][3] == f"{run_android_tests.DEVICE_DATA_DIR}/{name}", adb.commands[offset]
    assert adb.commands[-4][2:] == [str(cpp_dir / "tests" / "parity_data"), run_android_tests.DEVICE_TEST_DIR]
    assert adb.commands[-3][2:] == [str(cpp_dir.parent / "assets" / "fonts"), run_android_tests.DEVICE_TEST_DIR]
    assert pushed[0].parent.name == "x86_64-linux-android", pushed[0]
    run_scripts = [command[2] for command in adb.commands[-2:]]
    assert run_scripts[0].endswith("./itb_a_tests") and run_scripts[1].endswith("./itb_b_tests"), run_scripts
    assert "2 program(s) run, 0 failed" in printed, printed


def test_a_failing_program_fails_the_run_and_the_others_still_run() -> None:
    ndk_dir, cpp_dir = make_android_tree(["itb_a_tests", "itb_b_tests"])
    adb = FakeAdb(failing_text="./itb_a_tests")
    exit_code, printed = run_main(str(ndk_dir), cpp_dir, adb)
    assert exit_code == 1, printed
    assert adb.commands[-1][2].endswith("./itb_b_tests"), adb.commands[-1]
    assert "FAILED itb_a_tests" in printed and "FAILED itb_b_tests" not in printed, printed


def test_a_failed_push_stops_before_any_test_runs() -> None:
    ndk_dir, cpp_dir = make_android_tree(["itb_a_tests"])
    adb = FakeAdb(failing_text="push")
    exit_code, printed = run_main(str(ndk_dir), cpp_dir, adb)
    assert exit_code == 1 and "failed with exit code 1" in printed, printed
    assert not any("./itb_a_tests" in " ".join(command) for command in adb.commands), adb.commands


def test_a_build_without_test_programs_is_rejected_instead_of_passing() -> None:
    ndk_dir, cpp_dir = make_android_tree([])
    adb = FakeAdb()
    exit_code, printed = run_main(str(ndk_dir), cpp_dir, adb)
    assert exit_code == 1 and "no test programs" in printed, printed
    assert not adb.commands, adb.commands


def test_missing_test_data_stops_the_run_before_anything_is_pushed() -> None:
    ndk_dir, cpp_dir = make_android_tree(["itb_a_tests"])
    adb = FakeAdb()
    exit_code, printed = run_main(str(ndk_dir), cpp_dir, adb, data_dir=cpp_dir)
    assert exit_code == 1 and "test data folder not found" in printed, printed
    assert not adb.commands, adb.commands


def test_a_missing_parity_folder_stops_the_run_before_anything_is_pushed() -> None:
    ndk_dir, cpp_dir = make_android_tree(["itb_a_tests"])
    shutil.rmtree(cpp_dir / "tests" / "parity_data")
    adb = FakeAdb()
    exit_code, printed = run_main(str(ndk_dir), cpp_dir, adb)
    assert exit_code == 1 and "no parity fixtures found" in printed, printed
    assert not adb.commands, adb.commands


def test_a_missing_font_folder_stops_the_run_before_anything_is_pushed() -> None:
    ndk_dir, cpp_dir = make_android_tree(["itb_a_tests"])
    shutil.rmtree(cpp_dir.parent / "assets")
    adb = FakeAdb()
    exit_code, printed = run_main(str(ndk_dir), cpp_dir, adb)
    assert exit_code == 1 and "no font file found" in printed, printed
    assert not adb.commands, adb.commands


def test_the_android_presets_read_their_test_data_where_the_runner_puts_it() -> None:
    presets_text = Path(support.PROJECT_DIR, "cpp", "CMakePresets.json").read_text(encoding="utf-8")
    presets = {preset["name"]: preset for preset in json.loads(presets_text)["configurePresets"]}
    cache_variables = presets["android-base"]["cacheVariables"]
    assert cache_variables["ITB_TEST_DATA_DIR"] == run_android_tests.DEVICE_DATA_DIR
    assert cache_variables["ITB_PARITY_DATA_DIR"] == run_android_tests.DEVICE_PARITY_DATA_DIR
    assert cache_variables["ITB_FONT_DIR"] == run_android_tests.DEVICE_FONT_DIR


def test_a_given_build_tree_replaces_the_build_tree_of_the_preset() -> None:
    ndk_dir, cpp_dir = make_android_tree([])
    gradle_tree = cpp_dir.parent / "gradle_tree"
    write_file(gradle_tree / "test_programs" / "itb_gradle_tests")
    adb = FakeAdb()
    exit_code, printed = run_main(str(ndk_dir), cpp_dir, adb, build_dir=gradle_tree)
    assert exit_code == 0, printed
    assert any(command[-1].endswith("/itb_gradle_tests") for command in adb.commands if command[1] == "push")


def test_the_gradle_build_of_the_tests_reads_its_test_data_where_the_runner_puts_it() -> None:
    gradle_text = Path(support.PROJECT_DIR, "cpp", "platforms", "android", "library", "build.gradle.kts").read_text(
        encoding="utf-8"
    )
    for device_folder in (
        run_android_tests.DEVICE_DATA_DIR,
        run_android_tests.DEVICE_PARITY_DATA_DIR,
        run_android_tests.DEVICE_FONT_DIR,
    ):
        assert f'"{device_folder}"' in gradle_text or device_folder in gradle_text, device_folder


def test_a_folder_that_is_not_an_ndk_is_rejected() -> None:
    _, cpp_dir = make_android_tree(["itb_a_tests"])
    exit_code, printed = run_main(str(cpp_dir), cpp_dir, FakeAdb())
    assert exit_code == 1 and "is ANDROID_NDK_HOME an Android NDK?" in printed, printed


def test_an_unset_ndk_variable_is_named_in_the_error() -> None:
    _, cpp_dir = make_android_tree(["itb_a_tests"])
    exit_code, printed = run_main("", cpp_dir, FakeAdb())
    assert exit_code == 2 and "set the environment variable ANDROID_NDK_HOME" in printed, printed


def test_a_missing_adb_program_gives_a_clear_error() -> None:
    try:
        run_android_tests.run_command_in_console(["itb-no-such-program"])
    except run_android_tests.AndroidTestError as error:
        assert "platform-tools" in str(error), error
    else:
        raise AssertionError("a missing program did not raise")


if __name__ == "__main__":
    support.run_tests(globals())
