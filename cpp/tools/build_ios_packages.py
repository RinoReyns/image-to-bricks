"""Build the XCFramework of the C interface and test the Swift package and the SwiftUI test app on a simulator.

Steps (each one a sub-command), from the project folder on a Mac with Xcode, CMake and XcodeGen
(`brew install xcodegen`):
    python3 cpp/tools/build_ios_packages.py xcframework    # presets ios-device + ios-simulator -> ItbCapi.xcframework
    python3 cpp/tools/build_ios_packages.py test-package    # `xcodebuild test` of cpp/platforms/ios/ImageToBricks
    python3 cpp/tools/build_ios_packages.py test-app        # XcodeGen, then `xcodebuild test` of the SwiftUI app
`--simulator-architectures x86_64` builds the simulator half for an Intel Mac only (CI); the default builds
"arm64;x86_64". The app and the package need the XCFramework, so run `xcframework` first.
Exit code: 0 when the step passed, 1 when it failed or could not run.
"""

import argparse
import json
import shutil
import subprocess
import sys
import tempfile
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from pathlib import Path

import run_ios_simulator_tests as simulator
from run_ios_simulator_tests import SimulatorDevice, SimulatorTestError

CPP_DIR = Path(__file__).resolve().parent.parent
IOS_DIR = CPP_DIR / "platforms" / "ios"
PACKAGE_DIR = IOS_DIR / "ImageToBricks"
APP_DIR = IOS_DIR / "App"
XCFRAMEWORK_DIR = PACKAGE_DIR / "ItbCapi.xcframework"
MODULE_MAP = IOS_DIR / "xcframework" / "module.modulemap"
C_HEADER = CPP_DIR / "include" / "itb" / "capi" / "itb_capi.h"
CAPI_TARGET = "itb_capi"  # apps/capi/CMakeLists.txt: the C interface; CMake builds everything it links first
MERGED_LIBRARY_NAME = "libitb_capi_all.a"
CONFIGURATION_FOLDER_PREFIX = "Release-"  # Xcode: Release-iphoneos, Release-iphonesimulator
BUILD_ROOT = CPP_DIR / "build" / "xcframework"  # one build tree per preset; the presets' own trees stay untouched
DEVICE_PRESET = "ios-device"
SIMULATOR_PRESET = "ios-simulator"
DEFAULT_SIMULATOR_ARCHITECTURES = "arm64;x86_64"
APP_PROJECT_NAME = "ImageToBricksApp"
PACKAGE_NAME = "ImageToBricks"
NO_SIGNING = "CODE_SIGNING_ALLOWED=NO"

Command = Sequence[str]
DirectoryRunner = Callable[[Command, Path | None], int]
"""Runs one command (in the folder, when given) with its output on the console and returns its exit code."""
DirectoryReader = Callable[[Command, Path | None], str]
"""Runs one command that has to succeed (in the folder, when given) and returns its stdout."""


class IosPackageError(Exception):
    """A step could not be run or failed."""


@dataclass(frozen=True)
class Tools:
    """The ways to run commands; tests replace them."""

    run: DirectoryRunner
    read: DirectoryReader


def run_in_directory(command: Command, directory: Path | None) -> int:
    """Run a command with its output on the console; returns its exit code."""
    sys.stdout.flush()  # keeps our lines and the command's lines in order in a CI log
    try:
        return subprocess.run(command, check=False, cwd=directory).returncode
    except FileNotFoundError as error:
        raise IosPackageError(f"'{command[0]}' not found: run this on a Mac with Xcode, CMake and XcodeGen") from error


def read_in_directory(command: Command, directory: Path | None) -> str:
    """Run a command that has to succeed and return its stdout; its stderr goes to the console."""
    try:
        return subprocess.run(command, check=True, cwd=directory, stdout=subprocess.PIPE, text=True).stdout
    except FileNotFoundError as error:
        raise IosPackageError(f"'{command[0]}' not found: run this on a Mac with Xcode, CMake and XcodeGen") from error
    except subprocess.CalledProcessError as error:
        raise IosPackageError(f"'{' '.join(command)}' failed with exit code {error.returncode}") from error


def run_or_raise(tools: Tools, command: Command, directory: Path | None = None) -> None:
    """Run a command; raises when it does not end with exit code 0."""
    exit_code = tools.run(command, directory)
    if exit_code != 0:
        raise IosPackageError(f"'{' '.join(command)}' failed with exit code {exit_code}")


def configure_command(preset: str, architectures: str | None) -> list[str]:
    """The CMake configure of one preset in its own build tree, without the C++ tests."""
    command = ["cmake", "-S", str(CPP_DIR), "--preset", preset, "-B", str(BUILD_ROOT / preset), "-DITB_BUILD_TESTS=OFF"]
    if architectures:
        command.append(f"-DCMAKE_OSX_ARCHITECTURES={architectures}")
    return command


def build_command(preset: str) -> list[str]:
    """The CMake build of the C interface, which builds everything it links first."""
    return [
        "cmake",
        "--build",
        str(BUILD_ROOT / preset),
        "--config",
        "Release",
        "--target",
        CAPI_TARGET,
        "--parallel",
    ]


def find_static_libraries(build_tree: Path) -> list[Path]:
    """Every static library that the build of the C interface made (its own and those of the modules and third-party
    code it links): the `.a` files in the folders Xcode names for the configuration and the SDK."""
    found = sorted(
        library
        for library in build_tree.rglob("*.a")
        if library.parent.name.startswith(CONFIGURATION_FOLDER_PREFIX) and library.name != MERGED_LIBRARY_NAME
    )
    if not any(library.name == f"lib{CAPI_TARGET}.a" for library in found):
        raise IosPackageError(f"{build_tree}: no lib{CAPI_TARGET}.a below a {CONFIGURATION_FOLDER_PREFIX}* folder")
    return found


def merge_command(libraries: Sequence[Path], output: Path) -> list[str]:
    """`libtool -static`: the libraries as one (a Swift package links one binary, not forty static modules)."""
    return ["xcrun", "libtool", "-static", "-o", str(output), *map(str, libraries)]


def merge_libraries(tools: Tools, build_tree: Path) -> Path:
    """Merge the static libraries of a build tree into one file in the tree; returns it."""
    output = build_tree / MERGED_LIBRARY_NAME
    run_or_raise(tools, merge_command(find_static_libraries(build_tree), output))
    return output


def create_xcframework_command(libraries: Sequence[Path], headers: Path, output: Path) -> list[str]:
    """`xcodebuild -create-xcframework` with one headers folder per library."""
    command = ["xcodebuild", "-create-xcframework"]
    for library in libraries:
        command += ["-library", str(library), "-headers", str(headers)]
    return [*command, "-output", str(output)]


def stage_headers(folder: Path) -> Path:
    """The headers of the XCFramework: the C header and the module map that names the Swift module `ItbCapi`."""
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copy(C_HEADER, folder / C_HEADER.name)
    shutil.copy(MODULE_MAP, folder / MODULE_MAP.name)
    return folder


def build_xcframework(tools: Tools, simulator_architectures: str) -> None:
    """Build both presets and pack their libraries into ItbCapi.xcframework."""
    architectures_by_preset = {DEVICE_PRESET: None, SIMULATOR_PRESET: simulator_architectures}
    libraries = []
    for preset, architectures in architectures_by_preset.items():
        run_or_raise(tools, configure_command(preset, architectures))
        run_or_raise(tools, build_command(preset))
        libraries.append(merge_libraries(tools, BUILD_ROOT / preset))
    shutil.rmtree(XCFRAMEWORK_DIR, ignore_errors=True)
    with tempfile.TemporaryDirectory() as temporary:
        headers = stage_headers(Path(temporary) / "Headers")
        run_or_raise(tools, create_xcframework_command(libraries, headers, XCFRAMEWORK_DIR))


def choose_package_scheme(scheme_list_json: str) -> str:
    """The scheme of `xcodebuild -list -json` in a Swift package that runs its tests: "<name>-Package" when Xcode made
    one for the whole package, else the scheme of the library product."""
    try:
        listing = json.loads(scheme_list_json)
        schemes = (listing.get("workspace") or listing["project"])["schemes"]
    except (ValueError, KeyError, TypeError, AttributeError) as error:
        raise IosPackageError(f"unexpected scheme list from xcodebuild: {error!r}") from error
    for wanted in (f"{PACKAGE_NAME}-Package", PACKAGE_NAME):
        if wanted in schemes:
            return wanted
    raise IosPackageError(f"no scheme {PACKAGE_NAME} or {PACKAGE_NAME}-Package in {schemes}")


def xcodebuild_test_command(
    scheme_arguments: Command, phone: SimulatorDevice, simulator_architectures: str
) -> list[str]:
    """`xcodebuild test` on the phone; the simulator half is built for the given architectures only."""
    return [
        "xcodebuild",
        "test",
        *scheme_arguments,
        "-destination",
        f"platform=iOS Simulator,id={phone.udid}",
        f"ARCHS={simulator_architectures.replace(';', ' ')}",
        "ONLY_ACTIVE_ARCH=NO",
        NO_SIGNING,
    ]


def booted_phone(tools: Tools) -> SimulatorDevice:
    """The phone the tests run on, booted."""
    phone = simulator.chosen_phone(lambda command: tools.read(command, None))
    print(f"simulator: {phone.name}, iOS {'.'.join(map(str, phone.ios_version))} ({phone.udid})")
    simulator.boot_phone(phone, lambda command: tools.run(command, None))
    return phone


def run_package_tests(tools: Tools, simulator_architectures: str) -> None:
    """Run the XCTest of the Swift package (the robot fingerprint among them) on a simulator."""
    if not XCFRAMEWORK_DIR.is_dir():
        raise IosPackageError(f"{XCFRAMEWORK_DIR} is missing: run the sub-command xcframework first")
    scheme = choose_package_scheme(tools.read(["xcodebuild", "-list", "-json"], PACKAGE_DIR))
    phone = booted_phone(tools)
    command = xcodebuild_test_command(["-scheme", scheme], phone, simulator_architectures)
    run_or_raise(tools, command, PACKAGE_DIR)


def run_app_tests(tools: Tools, simulator_architectures: str) -> None:
    """Make the Xcode project with XcodeGen, build the SwiftUI app and run its tests on a simulator."""
    if not XCFRAMEWORK_DIR.is_dir():
        raise IosPackageError(f"{XCFRAMEWORK_DIR} is missing: run the sub-command xcframework first")
    run_or_raise(tools, ["xcodegen", "generate", "--spec", "project.yml"], APP_DIR)
    phone = booted_phone(tools)
    scheme_arguments = ["-project", f"{APP_PROJECT_NAME}.xcodeproj", "-scheme", APP_PROJECT_NAME]
    run_or_raise(tools, xcodebuild_test_command(scheme_arguments, phone, simulator_architectures), APP_DIR)


STEPS: dict[str, Callable[[Tools, str], None]] = {
    "xcframework": build_xcframework,
    "test-package": run_package_tests,
    "test-app": run_app_tests,
}


def main(arguments: Sequence[str] | None = None, tools: Tools | None = None) -> int:
    """Run one step; returns the exit code (0 passed, 1 failed)."""
    tools = tools or Tools(run_in_directory, read_in_directory)
    parser = argparse.ArgumentParser(description="Build the XCFramework and test the Swift package and the app.")
    parser.add_argument("step", choices=sorted(STEPS))
    parser.add_argument(
        "--simulator-architectures",
        default=DEFAULT_SIMULATOR_ARCHITECTURES,
        help="architectures of the simulator build, separated by ';' (default: %(default)s)",
    )
    options = parser.parse_args(arguments)
    try:
        STEPS[options.step](tools, options.simulator_architectures)
    except (IosPackageError, SimulatorTestError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    print(f"ios packages: {options.step} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
