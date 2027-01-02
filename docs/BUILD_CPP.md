# Build and run the C++ version, per platform

The C++ version (`cpp/`, library `itb`, command `itb`) builds the same LEGO instructions as `model_to_bricks.py`. Pick
your system; every section is complete on its own. Background: `docs/cpp_port/ARCHITECTURE.md`.

Every run needs a NEW `--outdir`. `itb --help` lists every option. Sample models are in `tests/fixtures/public/`.

- [Windows](#windows)
- [Linux](#linux)
- [macOS](#macos)
- [Android](#android)
- [iOS](#ios)
- [Tests and parity checks](#tests-and-parity-checks)
- [From Python (C API)](#from-python-c-api)

## Windows

You need Visual Studio 2022 (workload "Desktop development with C++"), CMake 3.28 or newer and Git. In cmd, from the
project folder:

```
git submodule update --init --recursive
cd cpp
cmake --preset windows-msvc
cmake --build --preset windows-msvc
ctest --preset windows-msvc
cd ..
cpp\build\windows-msvc\apps\itb\Release\itb.exe tests\fixtures\public\robot.glb --rotate-x 90 --target-studs 12 --hollow --base 2 --base-color Green --front down --pdf --outdir lego_output_robot_cpp
```

Debug build: the preset `windows-msvc-debug` (programs in `...\Debug\`).

## Linux

You need GCC 13 or Clang 18, CMake 3.28 or newer, Ninja and Git (Ubuntu 24.04: `sudo apt install build-essential cmake ninja-build git`).
From the project folder:

```
git submodule update --init --recursive
cd cpp
cmake --preset linux-gcc
cmake --build --preset linux-gcc
ctest --preset linux-gcc
cd ..
cpp/build/linux-gcc/apps/itb/itb tests/fixtures/public/robot.glb --rotate-x 90 --target-studs 12 --hollow --base 2 --base-color Green --front down --pdf --outdir lego_output_robot_cpp
```

Other presets: `linux-clang`, `linux-gcc-debug`, `linux-clang-debug`, and the checks `linux-tidy`, `linux-sanitize`,
`linux-coverage`.

## macOS

You need Xcode (or its command-line tools: `xcode-select --install`), Homebrew, and then
`brew install cmake ninja python`. The preset builds one universal binary (arm64 and x86_64); the tests run on the Mac's own CPU. Clone, fetch the
submodules (the libraries in `cpp/third_party`; without them CMake stops) and run:

```
git clone https://github.com/RinoReyns/image-to-bricks.git
cd image-to-bricks
git submodule update --init --recursive
cd cpp
cmake --preset macos
cmake --build --preset macos
ctest --preset macos
cd ..
cpp/build/macos/apps/itb/itb tests/fixtures/public/robot.glb --rotate-x 90 --target-studs 12 --hollow --base 2 --base-color Green --front down --pdf --outdir lego_output_robot_cpp
```

Debug build: the preset `macos-debug`. In an existing clone, start at the `git submodule update` line. The parity checks
need a Python environment: see "Tests and parity checks".

## Android

You need Android Studio (or the SDK command-line tools), JDK 21, the NDK r30 and CMake 3.31 from the SDK manager. The
app is a Gradle project; it builds the C++ itself. With a phone (Settings, About phone, tap "Build number" seven
times, Developer options, USB debugging on) or an emulator listed by `adb devices`:

```
git submodule update --init --recursive
cd cpp/platforms/android
gradlew.bat installDebug -Pitb.abis=arm64-v8a
```

Linux and macOS: `./gradlew installDebug -Pitb.abis=arm64-v8a` (an x86_64 emulator: `-Pitb.abis=x86_64`). Open
"Image to Bricks", choose Robot or a .glb, tap Build, then Open PDF.

Tests on a running emulator: `gradlew connectedCheck -Pitb.abis=x86_64 -Pitb.buildTests=true`. The C++ test programs
on a device: `python cpp/tools/run_android_tests.py --preset android-x86_64` (after building that preset with
`ANDROID_NDK_HOME` set).

## iOS

You need a Mac with full Xcode, CMake, Python 3 and XcodeGen (`brew install cmake xcodegen`). There is no real-iPhone
run yet; the tests use the simulator. From the project folder:

```
git submodule update --init --recursive
python3 cpp/tools/build_ios_packages.py xcframework
python3 cpp/tools/build_ios_packages.py test-package
python3 cpp/tools/build_ios_packages.py test-app
```

To open the app in Xcode: `cd cpp/platforms/ios/App`, `xcodegen generate`, open `ImageToBricksApp.xcodeproj`.
The C++ test programs alone: `cmake -S cpp --preset ios-simulator`,
`cmake --build cpp/build/ios-simulator --config Release`, `python3 cpp/tools/run_ios_simulator_tests.py`.

## Tests and parity checks

`ctest --preset linux-gcc` (from `cpp/`, with your platform's preset) runs the unit and parity tests. The parity tools also need Python 3.12 or newer
in a virtual environment. Set it up once, in the project folder:

```
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements.txt -r requirements-dev.txt
```

`requirements.txt` is what the brick step runs on; `requirements-dev.txt` adds the test tools, among them `pypdfium2`, which
`compare_builds.py` needs to read the PDFs (CI installs both files the same way). Windows (cmd): `python -m venv .venv`, `.venv\Scripts\activate`,
`python -m pip install -r requirements.txt -r requirements-dev.txt`. Then, from the
project folder with the environment active (Windows: `python` and `cpp\build\...`):

```
python3 cpp/tools/parity/report.py cpp/build/linux-gcc --require cpp/tools/parity/required_metrics.txt
python3 cpp/tools/parity/compare_builds.py --itb cpp/build/linux-gcc/apps/itb/itb --workdir parity_builds_new
```

With another preset, change `linux-gcc` in both lines (Windows: `cpp\build\windows-msvc` and
`cpp\build\windows-msvc\apps\itb\Release\itb.exe`; macOS: `cpp/build/macos`). Use a new `--workdir` for every run.

`report.py` writes `parity_report.md`, the table of Python-versus-C++ metrics; `compare_builds.py` builds every test
case with Python and with `itb` and compares the results. `cpp/tools/parity/benchmark.py` measures the speed.

## From Python (C API)

The shared library `itb_capi` (target `itb_capi_shared`) has a plain C interface, `cpp/include/itb/capi/itb_capi.h`;
`cpp/tools/itb_capi.py` loads it with `ctypes`. The Android and iOS apps use the same interface.
