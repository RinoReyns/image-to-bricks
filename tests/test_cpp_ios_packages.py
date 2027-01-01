"""cpp/tools/build_ios_packages.py: the commands of each step and how failures are reported, with a fake shell."""

import contextlib
import io
import json
import os
import sys
from collections.abc import Sequence
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

import build_ios_packages as packages
from run_ios_simulator_tests import SimulatorDevice

RUNTIME = "com.apple.CoreSimulator.SimRuntime.iOS-26-5"
DEVICE_LIST = json.dumps({"devices": {RUNTIME: [{"udid": "PHONE-1", "name": "iPhone 17"}]}})


class FakeShell:
    """Records every command and its folder; a command containing failing_text ends with exit code 1."""

    def __init__(self, failing_text: str = "", scheme_list: str = "") -> None:
        self.calls: list[tuple[list[str], Path | None]] = []
        self.failing_text = failing_text
        self.scheme_list = scheme_list or json.dumps({"workspace": {"schemes": ["ImageToBricks-Package"]}})

    def run(self, command: Sequence[str], directory: Path | None) -> int:
        """Record the command; returns its pretended exit code."""
        self.calls.append((list(command), directory))
        return int(bool(self.failing_text) and self.failing_text in " ".join(command))

    def read(self, command: Sequence[str], directory: Path | None) -> str:
        """Record the command; returns the pretended device list or scheme list."""
        self.calls.append((list(command), directory))
        return DEVICE_LIST if "simctl" in command else self.scheme_list

    def tools(self) -> packages.Tools:
        """The fake as the step functions take it."""
        return packages.Tools(self.run, self.read)


def run_main(shell: FakeShell, *arguments: str) -> tuple[int, str]:
    """Exit code and printed text (stdout and stderr) of one run."""
    printed = io.StringIO()
    with contextlib.redirect_stdout(printed), contextlib.redirect_stderr(printed):
        exit_code = packages.main(list(arguments), shell.tools())
    return exit_code, printed.getvalue()


def test_the_simulator_preset_is_configured_with_the_given_architectures() -> None:
    command = packages.configure_command("ios-simulator", "x86_64")
    assert "--preset" in command and "ios-simulator" in command
    assert "-DCMAKE_OSX_ARCHITECTURES=x86_64" in command and "-DITB_BUILD_TESTS=OFF" in command


def test_the_device_preset_keeps_the_architecture_of_the_preset() -> None:
    assert not [part for part in packages.configure_command("ios-device", None) if "ARCHITECTURES" in part]


def test_the_build_names_the_c_interface_target_in_the_presets_own_tree() -> None:
    command = packages.build_command("ios-device")
    assert command[command.index("--target") + 1] == "itb_capi"
    assert str(packages.BUILD_ROOT / "ios-device") in command


def test_the_xcframework_command_pairs_each_library_with_the_headers() -> None:
    libraries = [Path("device/lib.a"), Path("sim/lib.a")]
    command = packages.create_xcframework_command(libraries, Path("Headers"), Path("Out.xcframework"))
    assert command[:2] == ["xcodebuild", "-create-xcframework"]
    assert command.count("-headers") == 2 and command[-2:] == ["-output", "Out.xcframework"]


def make_build_tree(*library_paths: str) -> Path:
    """New synthetic build tree holding empty files at the given relative paths."""
    tree = Path(support.make_temp_dir("ios_libraries"))
    for relative_path in library_paths:
        (tree / relative_path).parent.mkdir(parents=True, exist_ok=True)
        (tree / relative_path).write_bytes(b"")
    return tree


def test_the_static_libraries_of_the_configuration_folders_are_found() -> None:
    tree = make_build_tree(
        "apps/capi/Release-iphoneos/libitb_capi.a",
        "src/core/Release-iphoneos/libitb_core.a",
        "CMakeFiles/CompilerIdC/libprobe.a",
        "Release-iphoneos/libitb_capi_all.a",
    )
    names = [library.name for library in packages.find_static_libraries(tree)]
    assert names == ["libitb_capi.a", "libitb_core.a"], names


def test_a_build_tree_without_the_c_interface_library_is_refused() -> None:
    tree = make_build_tree("src/core/Release-iphoneos/libitb_core.a")
    try:
        packages.find_static_libraries(tree)
    except packages.IosPackageError as error:
        assert "libitb_capi.a" in str(error), error
    else:
        raise AssertionError("a tree without the C interface was accepted")


def test_the_merge_command_writes_one_library_from_all_of_them() -> None:
    command = packages.merge_command([Path("a.a"), Path("b.a")], Path("out.a"))
    assert command == ["xcrun", "libtool", "-static", "-o", "out.a", "a.a", "b.a"]


def test_the_headers_hold_the_c_header_and_the_module_map() -> None:
    folder = packages.stage_headers(Path(support.make_temp_dir("ios_headers")) / "Headers")
    assert sorted(path.name for path in folder.iterdir()) == ["itb_capi.h", "module.modulemap"]
    assert "module ItbCapi" in (folder / "module.modulemap").read_text(encoding="utf-8")


def test_the_scheme_of_the_whole_package_is_preferred() -> None:
    both = json.dumps({"workspace": {"schemes": ["ImageToBricks", "ImageToBricks-Package"]}})
    assert packages.choose_package_scheme(both) == "ImageToBricks-Package"
    assert packages.choose_package_scheme(json.dumps({"project": {"schemes": ["ImageToBricks"]}})) == "ImageToBricks"


def test_an_unusable_scheme_list_is_reported() -> None:
    for text in ("not json", json.dumps({"workspace": {"schemes": ["Other"]}})):
        try:
            packages.choose_package_scheme(text)
        except packages.IosPackageError:
            continue
        raise AssertionError(f"{text} was accepted")


def test_the_test_command_targets_the_phone_and_switches_signing_off() -> None:
    phone = SimulatorDevice("PHONE-1", "iPhone 17", (26, 5))
    command = packages.xcodebuild_test_command(["-scheme", "S"], phone, "arm64;x86_64")
    assert "platform=iOS Simulator,id=PHONE-1" in command
    assert "ARCHS=arm64 x86_64" in command and "CODE_SIGNING_ALLOWED=NO" in command


def test_a_step_that_needs_the_xcframework_says_so_when_it_is_missing() -> None:
    if packages.XCFRAMEWORK_DIR.exists():
        return
    exit_code, printed = run_main(FakeShell(), "test-package")
    assert exit_code == 1 and "run the sub-command xcframework first" in printed, printed


def test_a_failing_command_ends_the_step_with_exit_code_1() -> None:
    exit_code, printed = run_main(FakeShell(failing_text="--target"), "xcframework")
    assert exit_code == 1 and "failed with exit code 1" in printed, printed


def test_the_real_runners_report_exit_codes_and_missing_programs() -> None:
    assert packages.run_in_directory([sys.executable, "-c", "raise SystemExit(3)"], None) == 3
    assert packages.read_in_directory([sys.executable, "-c", "print('out')"], None) == "out\n"
    for call in (packages.run_in_directory, packages.read_in_directory):
        try:
            call(["itb-no-such-program"], None)
        except packages.IosPackageError as error:
            assert "Mac with Xcode" in str(error), error
        else:
            raise AssertionError("a missing program did not raise")
    try:
        packages.read_in_directory([sys.executable, "-c", "raise SystemExit(3)"], None)
    except packages.IosPackageError as error:
        assert "exit code 3" in str(error), error
    else:
        raise AssertionError("a failing command did not raise")


if __name__ == "__main__":
    support.run_tests(globals())
