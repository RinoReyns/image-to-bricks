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
- Third-party code lives in `cpp/third_party` (git submodules) and is added as `SYSTEM`.
- Presets (`cpp/CMakePresets.json`): `windows-msvc`, `linux-gcc`, `linux-clang`, `macos`, each also as `-debug`.
  Build trees: `cpp/build/<preset>/`.

First checkout: `git submodule update --init --recursive`. Then, in `cpp/`:

```
cmake --preset linux-gcc
cmake --build --preset linux-gcc
ctest --preset linux-gcc
```

## Pinned versions (in use)

| Item | Version |
|---|---|
| C++ standard | C++20, no compiler extensions |
| CMake | >= 3.28, presets schema 6 |
| Windows | Visual Studio 2022 generator, x64 |
| Linux | tested with GCC 13.3.0, Clang 18.1.3, Ninja 1.11.1 |
| googletest | v1.18.0 (submodule) |

## Versions checked on 2026-12-03, pinned by the step that adds them

| Item | Newest found | Step |
|---|---|---|
| gersemi | 0.29.2 | P0.2 |
| clang-format (PyPI wheel) | 23.1.5 (tag of the wheel repository) | P0.2 |
| clang-tidy (PyPI wheel) | not checked | P0.2 |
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
| Linux (GCC, Clang) | built and tested |
| Windows (MSVC) | preset added, built by the user |
| macOS | preset added, not built yet (CI in P0.3) |
| Android, iOS | not added yet (P0.5, P0.6) |
