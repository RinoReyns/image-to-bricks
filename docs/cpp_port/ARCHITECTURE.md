# C++ port: architecture

Plan and rules: `PLAN.md`. This file records what exists and which versions are pinned.

## Modules

| Module (target) | Folder | Python source | Contents |
|---|---|---|---|
| `itb::core` | `cpp/src/core`, `cpp/include/itb/core` | `consts.py` | units and the colour palette |

`core` is a folder, not a namespace: its content mirrors modules at the top of the Python package, so it lives in
`itb`. Sub-packages of Python get their own namespace (`itb::mesh`, `itb::colours`, ...).

## Build

- `itb_add_module` (`cpp/cmake/ItbModule.cmake`) creates every library module with the warnings of PLAN.md 5.2 as
  errors and the floating-point rules of 4.4.
- `itb_add_test` (`cpp/tests/CMakeLists.txt`) creates a GoogleTest program with assertions on (`NDEBUG` removed from the flags of
  `cpp/tests/` only).
- `itb_enable_static_analysis` (`cpp/cmake/ItbStaticAnalysis.cmake`) runs clang-tidy on the same targets when the
  preset `linux-tidy` switches it on.
- Third-party code lives in `cpp/third_party` (git submodules) and is added as `SYSTEM`.
- `itb_apply_target_rules` (`cpp/cmake/ItbModule.cmake`) gives modules and tests the same rules, including the
  sanitizers (`ItbSanitizers.cmake`) and the coverage instrumentation (`ItbCoverage.cmake`) a preset switches on.
- Presets (`cpp/CMakePresets.json`): `windows-msvc`, `linux-gcc`, `linux-clang`, `macos`, each also as `-debug`;
  the Linux checks `linux-tidy`, `linux-sanitize` and `linux-coverage`. Build trees: `cpp/build/<preset>/`.

First checkout: `git submodule update --init --recursive`. Then, in `cpp/`:

```
cmake --preset linux-gcc
cmake --build --preset linux-gcc
ctest --preset linux-gcc
```

## CI

`.github/workflows/cpp_ci.yml` runs on every pull request, and on pushes to `main` that change `cpp/`,
`docs/cpp_port/`, `.gitmodules`, `.pre-commit-config.yaml`, a `cpp_*.yml` workflow or `requirements-dev.in` / `.txt`
(the C++ tool pins). It calls the reusable workflows `cpp_desktop.yml` and `cpp_quality.yml`.

`cpp-passed` is the one C++ job that branch protection requires: it always runs and fails unless every workflow in
its `needs` succeeded. A new C++ workflow must be added to that list. Pull requests are not filtered by path, because
a required check of a skipped workflow stays pending.

`cpp_desktop.yml` configures, builds and tests Release and Debug:

| Runner | Preset |
|---|---|
| `windows-2022` | `windows-msvc` |
| `ubuntu-24.04` | `linux-gcc` |
| `ubuntu-24.04` | `linux-clang` |
| `macos-latest` (arm64) | `macos` (universal binary, tests run the arm64 half) |
| `macos-15-intel` (x86_64) | `macos` (universal binary, tests run the x86_64 half) |

- The Windows runner is not `windows-latest`: that image has Visual Studio 2026, and the `windows-msvc` preset uses
  the Visual Studio 2022 generator. Moving to 2026 means changing the preset and the development PC together.
- GitHub supports `macos-15-intel` until August 2027; it is the planned end of the Intel macOS job.
- Dependabot (`gitsubmodule`) proposes updates of `cpp/third_party`. Check that a proposed commit is a release tag
  newer than the pinned one before merging it.
- googletest is ignored by Dependabot and updated by hand: its releases since v1.15 are tagged off the default
  branch, so Dependabot proposes the older v1.14.0. To update, run from the repo root with the new tag in place of
  `v1.18.0`:
  `git -C cpp/third_party/googletest fetch --tags`, `git -C cpp/third_party/googletest checkout v1.18.0`, then commit
  `cpp/third_party/googletest` and the version below.

`cpp_quality.yml` (all on `ubuntu-24.04`):

| Job | What it runs |
|---|---|
| `format and source rules` | the pre-commit hooks `clang-format`, `gersemi`, `cpp-source-rules` with the pinned tools |
| `linux-tidy` | preset `linux-tidy` with the pinned clang-tidy: build (all findings) and tests |
| `linux-sanitize` | preset `linux-sanitize`: Clang, ASan + UBSan, every finding fails the test |
| `linux-coverage` | preset `linux-coverage`, tests, then the target `coverage`: gcovr, lines >= 90 %, branches >= 75 % |
| `doxygen` | `doxygen Doxyfile` in `cpp/`: undocumented declarations, parameters or return values are errors |

gcovr and Doxygen come from the runner's Ubuntu packages (apt), so their versions change only with the runner image.
Coverage counts `cpp/src` and `cpp/include`; branches include the ones the compiler adds for exceptions.

## Format and lint

| Check | Settings | Runs |
|---|---|---|
| clang-format | `cpp/.clang-format` | pre-commit, every platform |
| gersemi (CMake) | `cpp/.gersemirc` | pre-commit, every platform |
| source rules (PLAN.md 5.5) | `cpp/tools/check_source_rules.py` | pre-commit, every platform; tests in `tests/` |
| clang-tidy | `cpp/.clang-tidy`, `cpp/tests/.clang-tidy` | preset `linux-tidy` (venv active), CI |
| Doxygen | `cpp/Doxyfile` | CI |

The tools come from `requirements-dev.txt`. `requirements-dev.txt` is compiled on Linux with Python 3.12.

## Pinned versions (in use)

| Item | Version |
|---|---|
| C++ standard | C++20, no compiler extensions |
| CMake | >= 3.28, presets schema 6 |
| Windows | Visual Studio 2022 generator, x64 |
| Linux | tested with GCC 13.3.0, Clang 18.1.3, Ninja 1.11.1 |
| googletest | v1.18.0 (submodule) |
| clang-format (PyPI wheel) | 23.1.5 (`requirements-dev.in`) |
| clang-tidy (PyPI wheel) | 23.1.6 (`requirements-dev.in`) |
| gersemi | 0.29.2 (`requirements-dev.in`) |
| gcovr, Doxygen | the Ubuntu 24.04 packages (CI only, not pinned here) |

## Versions checked on 2026-12-03, pinned by the step that adds them

| Item | Newest found | Step |
|---|---|---|
| cgltf | v1.15 | P0.7 |
| stb | commit 6b5799bae8a1 (no tags) | P3.1 |
| nanoflann | v1.10.0 | P4.1 |
| nlohmann/json | v3.12.0 | P1.2 |
| CLI11 | v2.7.2 | P0.7 / P8.1 |
| libharu | v2.4.6 | P7.4 |
| zlib | v1.3.2 or v1.4 (check which is stable) | P7.4 |
| picosha2 | v1.0.1 | P2.5 |
| Android NDK (LTS) | r30 (30.0.16248370) | P0.5 |
| Android Gradle plugin / Gradle / Kotlin | 9.5.0 / 9.9.3 / check at P9.2 | P9.2 |
| Xcode | 27.2 | P0.6 |

## Platforms

| Platform | State |
|---|---|
| Linux (GCC, Clang) | built and tested, in CI with clang-tidy, sanitizers and coverage |
| Windows (MSVC) | built and tested by the user, in CI |
| macOS (arm64, x86_64) | in CI |
| Android, iOS | not added yet (P0.5, P0.6) |
