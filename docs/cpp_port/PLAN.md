# C++ port of image-to-bricks: execution plan

Written 2026-12-03. This is the plan an agent (Claude Sonnet) follows step by step. Read the whole file before the
first step, then work through the steps in order. Keep the **Status** table up to date: one line per finished step,
in the same commit as the step.

## Status

| Step | State | Commit | Model | Notes |
|---|---|---|---|---|
| P0.1 | done | branch `cpp/p0-1-skeleton` | Sonnet (Sonnet 5.5) | linux-gcc and linux-clang (Release + Debug) 10/10 tests in the cloud; windows-msvc and the Linux GPU machine: user; macos not built yet |
| P0.2 | done | branch `cpp/p0-2-format-lint` | Sonnet (Sonnet 5.5) | cloud: linux-tidy (clang-tidy 18.1.3, not the pinned 23.1.4) and linux-gcc / linux-clang (Release + Debug) 10/10, checker tests 12/12; Windows: pre-commit with the pinned tools, windows-msvc (Release + Debug) 10/10, run_all 69/69; the first run of the pinned clang-tidy 23.1.4 found `#pragma once` and a missing trailing comma: fixed with include guards (user's choice) |
| P0.3 | done | branch `cpp/p0-3-desktop-ci` | Sonnet (Sonnet 5.5) | `cpp_ci.yml` + `cpp_desktop.yml`, Dependabot `gitsubmodule`; Windows job on `windows-2022` (`windows-latest` has Visual Studio 2026, the preset needs 2022); cloud: the steps of the linux-gcc and linux-clang jobs, Release + Debug, 10/10; windows-msvc: user; the first macOS run failed on a CMake 4.5 diagnostic in googletest, ignored for that folder only (5.6, user's yes); Linux GPU machine skipped (user's choice: GitHub CI covers Linux) |
| P0.4 | done | branch `cpp/p0-4-quality-ci` | Sonnet (Sonnet 5.5) | `cpp_quality.yml` (format and source rules, linux-tidy, linux-sanitize, linux-coverage, Doxygen), `cpp-passed` job, C++ CI on every PR, Linux testing rule (2.3, 2.5), Dependabot ignores googletest; cloud: linux-gcc / linux-clang (Release + Debug) and linux-tidy (clang-tidy 18.1.3) 11/11, linux-sanitize with GCC instead of Clang 11/11, coverage counted from raw gcov data: lines 100 %, branches 80 %; not run in the cloud (tools missing): gcovr, Doxygen, gersemi, the pinned clang tools; Windows (user): windows-msvc (Release + Debug) 11/11, run_all 69/69 (2 cases skipped: no GPU setup, no symlink right); the same PR also drops macOS from the Python CI (`ci.yml`, CLAUDE.md, README.md; user's choice: one PR); the first Doxygen run in CI failed without Graphviz: diagrams off (`HAVE_DOT = NO`) |
| P0.5 | done | branch `cpp/p0-5-android` | Sonnet (Sonnet 5.5) | `android-arm64` / `android-x86_64` presets (NDK r30), `cpp_android.yml` in the `needs` of `cpp-passed`, `cpp/tools/run_android_tests.py` + tests; no test data to push yet (comes with P0.7); cloud: linux-gcc / linux-clang (Release + Debug) and linux-tidy (clang-tidy 18.1.3) 11/11, linux-sanitize with GCC 11/11, the new Python tests 7/7, source rules, the Android presets and the runner rehearsed with a stand-in toolchain and adb; not run in the cloud: any NDK build or emulator (no download), gcovr, Doxygen, gersemi, vulture, the pinned clang tools, the full Python suite (no trimesh): Android first builds in CI; Windows (user): windows-msvc (Release + Debug) 11/11, run_all 70/70 (2 cases skipped: no GPU setup, no symlink right); the same PR also comments out the `macos-latest` C++ job and adds `ubuntu-24.04-arm` (user's choice: one PR) |
| P0.6 | done | branch `cpp/p0-6-ios` | Sonnet (Sonnet 5.5) | `ios-device` / `ios-simulator` presets, `cpp_ios.yml` (`macos-26-intel`, Xcode 26.6) in the `needs` of `cpp-passed`, `cpp/tools/run_ios_simulator_tests.py` + tests; iOS deployment target raised from 15.0 to 16.3 for `std::format` (user's yes 2026-12-05, 3.3); cloud: linux-gcc / linux-clang (Release + Debug) and linux-tidy (clang-tidy 18.1.3) 11/11, linux-sanitize with GCC 11/11, the new Python tests 8/8, source rules, ruff 0.16.9 and mypy on the new files, the runner rehearsed with a multi-config Linux build and a stand-in xcrun; not run in the cloud: any iOS build or simulator (no macOS), gcovr, Doxygen, gersemi, vulture, the full Python suite (no trimesh): iOS first builds in CI; Windows (user): windows-msvc (Release + Debug) 11/11, the iOS script tests 8/8, run_all 71/71 (2 cases skipped: no GPU setup, no symlink right), every pre-commit hook passed (requirements check is Linux only) |
| P0.7 | done | branch `cpp/p0-7-thin-slice` | Sonnet (Sonnet 5.5) | submodule cgltf v1.15, modules `mesh` and `cli`, program `itb` (triangle count and bounding box); cgltf 1.15 has published CVEs: its affected functions are not called, own bounds checks instead, sparse accessors rejected (user's yes 2026-12-05); test data path = `ITB_TEST_DATA_DIR`, copied to the device by `run_android_tests.py`; cloud: linux-gcc / linux-clang (Release + Debug) and linux-tidy (clang-tidy 18.1.3) 43/43, linux-sanitize with GCC 43/43, coverage counted from raw gcov data: lines 99 %, branches 77 %, the Python tests of the C++ tools 29/29, source rules, ruff 0.16.9, mypy on the changed files; not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools, the full Python suite (no trimesh); Windows (user): windows-msvc (Release + Debug) 43/43, `itb` and trimesh give the same triangle count and bounding box for robot.glb, the Android script tests 9/9, run_all 71/71 (2 cases skipped: no GPU setup, no symlink right) |
| P0 checks bite | done | no commit (throw-away) | Sonnet (Sonnet 5.5) | user's pick; unused variable and narrowing fail linux-gcc, linux-clang, linux-tidy; 6 parameters fail linux-tidy only (`readability-function-size`); clang-tidy 18.1.3 locally, not the pinned 23.1.6; no MSVC run |
| Gate P0 | done | `main` `8825762` | Opus (Opus 5.5) | CI green on `main` (user); checks bite sufficient; `ARCHITECTURE.md` pins match the repo (submodules = tags v1.18.0 / v1.15) |
| P1.1 | done | branch `cpp/p1-1-stage-fixtures` | Sonnet (Sonnet 5.5) | `cpp/tools/parity/` (recording wrappers, fixture writer, `--check`), `cpp_parity.yml` in the `needs` of `cpp-passed`; recorded so far: stock loading, the whole build and the functions `pipeline.py` calls, plus `downsample_voxels` (later steps add their inner functions); cloud: the new tests 14/14, ruff, mypy (one finding in `palette_matching.py` from the cloud's newer OpenCV, also without this change), source rules, the recorder rehearsed on the three cases with stand-ins for the mesh and colour functions; not run in the cloud (no trimesh): the real recording, vulture, the full Python suite; Windows (user): fixtures recorded, `--check` up to date, the new tests 14/14, run_all 72/72 (2 cases skipped: no GPU setup, no symlink right), pre-commit passed except `end-of-file-fixer`, which took raw `.bin` arrays for text and appended a newline: excluded for `cpp/tests/parity_data/*.bin` (5.6, user's yes) |
| P1.2 | done | branch `cpp/p1-2-fixture-reader` | Sonnet (Sonnet 5.5) | `cpp/tests/parity/fixture.hpp` / `.cpp` (program `itb_parity_tests`), `itb/core/grid.hpp` (`Grid3D<T>`), submodule nlohmann/json v3.12.0 (shallow), Android runner pushes `parity_data`; option structs come with P2.1 (options are read as JSON values); cloud: linux-gcc / linux-clang (Release + Debug) and linux-tidy (clang-tidy 18.1.3) 68/68, linux-sanitize with GCC 68/68, coverage counted from raw gcov data: lines 99 %, branches 78 %, the Python tests of the C++ tools 44/44, source rules, ruff 0.16.9, mypy on the changed files; not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools, the full Python suite; Windows (user): windows-msvc (Release + Debug) 68/68, the Android script tests 10/10, run_all 72/72 (2 cases skipped: no GPU setup, no symlink right); the first CI run of the pinned clang-tidy found a missing trailing comma in `fixture.cpp` (`readability-trailing-comma`): added |
| P1.3 | done | branch `cpp/p1-3-model-json` | Sonnet (Sonnet 5.5) | `itb/core/model.hpp` (`PlacedBrick`, `Accent`, `LegoModel`), `model_json` (`model_to_json_text` / `parse_model_json_text`), `cpp/tools/parity/model_json.py` + `compare_builds.py` (fingerprint + inventory CSV); the `--save-model-json` option of `itb` waits for the first step that builds a model (P8.1): nothing in `itb` makes one yet; the example file `tests/fixtures/public/model_json_example.json` is written by the Python helper and read and written back byte for byte by the C++ test (also on Android); nlohmann/json now builds in every configuration (core depends on it); new check exception: gcovr `--exclude-throw-branches` (5.6, user's yes 2026-12-06: raw gcov branches 65.5 % with, 79.6 % without exception branches); cloud: linux-gcc / linux-clang (Release + Debug) and linux-tidy (clang-tidy 18.1.3) 85/85, linux-sanitize with GCC 85/85 (2 older parity-data tests not run: files not copied to the cloud), coverage counted from raw gcov data: lines 98.7 %, branches 79.6 % without exception branches, the Python tests of the C++ tools (new file 10/10, Android runner 10/10), source rules, ruff 0.16.9, mypy on the new files; not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools, the full Python suite |
| Gate P1 | done | `main` `80ffa5d` | Opus (Opus 5.5) | CI green on `main` (user); cloud (linux-gcc, 88/88): a throw-away program read `build_model.json` of robot, frog and bear into the C++ `LegoModel` and wrote the model files; `compare_builds.py` gave the golden fingerprint and inventory for all three, and the C++ files are byte for byte the files `model_json.py` writes; planted changes (colour, height, notch, grid cell, base layers, one piece fewer) all fail with exit 1; piece order does not count (the fingerprint sorts the pieces); no golden case has accents, so accents are covered only by the example file; submodules = tags (json v3.12.0, cgltf v1.15, googletest v1.18.0); the C++ -> file -> `compare_builds.py` chain is not in CI yet: step P1.4 (user's yes 2026-12-06); `report.py` moved to P2.1, the canonical fingerprint test to P8.2, the accents gap noted in 4.1 |
| P1.4 | done | branch `cpp/gate-p1` (same PR as the Gate P1 docs, user's override of 2.2 on 2026-12-06) | Sonnet (Sonnet 5.5) | `make_stage_fixtures.py` also writes `parity_data/<case>/build_model.model.json` (the final model of the stage `build_model`, written by `model_json.py`; shared helpers `load_final_model` / `write_final_model_file` in `cpp/tools/parity/stage_model.py`, LF line ends on every OS); `--check` already compared every `.json` file, so it fails on a stale model file too (new tests); the C++ test `ModelFixture.EveryGoldenModelIsWrittenAsTheModelFilePythonWrote` writes the final model of robot, frog and bear with `model_to_json_text` and compares it with that file byte for byte (read in binary mode); `fixture_data_test.cpp` skips `*.model.json` when it lists stage files; `.gitattributes` has `* text=auto eol=lf`, so the files are LF on every checkout, and the pre-commit whitespace hooks leave them unchanged (checked: no trailing spaces, one final newline); the Android runner pushes the whole folder `parity_data` (unchanged); the three files were written in the cloud from `build_model.json` (no trimesh), not re-recorded: the user runs `make_stage_fixtures.py` and `--check` on Windows; cloud: linux-gcc / linux-clang (Release + Debug) and linux-tidy (clang-tidy 18.1.3) 89/89, linux-sanitize with GCC 89/89, changed model file / CRLF / extra newline make the new test fail, the Python tests of the C++ tools (model file 14/14, stage fixtures 16/16, Android runner 10/10, source rules 12/12), ruff 0.16.9, mypy on the new files; not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools, the real recording (no trimesh), the full Python suite |
| P2.1 | done | branch `cpp/p2-1-options` | Sonnet (Sonnet 5.5) | `itb/core/options.hpp` (header only; every group of `options.py` as a struct with the same names and defaults, named constants for the defaults; the Python `Accent` is `AccentOption` because `itb::Accent` is the placed accent of the model; `scale_boxes` comes with P8.1, where `--boxes-for-studs` is read); `cpp/tools/parity/option_defaults.py` writes the fixture `parity_data/option_defaults.json` (`BuildOptions()` and the defaults of `LayeredBaseOptions`, which `BuildOptions()` never reaches) and `make_stage_fixtures.py` records it, so `--check` finds it stale; C++ test helpers `tests/parity/options_json.*` (one field list reads and writes the Python JSON form; `count_differing_values`) and `metric.*` (the metric line); tests: `OptionDefaults.EveryDefaultIsTheValuePythonHas` (values differing, tolerance 0; three planted defaults gave 3), the robot options read from `build_model.json` = defaults + the case's settings, robot / frog / bear options read and written back unchanged; `cpp/tools/parity/report.py` (the table `parity_report.md` from the metric lines in `Testing/Temporary/LastTest.log`; format in ARCHITECTURE.md, "Parity metrics"); Python tests `test_cpp_option_defaults.py` 8/8, `test_cpp_parity_report.py` 12/12; cloud: linux-gcc / linux-clang (Release + Debug) and linux-tidy (clang-tidy 18.1.3) 101/101, linux-sanitize with GCC 101/101 (clang's sanitizer runtime is missing in the cloud: the link of `itb` fails), source rules, ruff 0.16.9, mypy on the new files; not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools (23), the real recording (no trimesh: `option_defaults.json` was written with trimesh stubbed from `BuildOptions()`), the full Python suite |
| P2.2 | done | branch `cpp/p2-2-stock` | Sonnet (Sonnet 5.5) | `itb/core/stock.hpp` + `src/core/stock.cpp` (loading half of `Stock.from_csv`: `Stock` with `have` / `specials` / `l_have`, `load_stock_file` / `load_stock_text`, the two console lines as `notes`; the ledger of used pieces and the report come with P5 / P7), `csv_reader` (Python `csv.reader` rules), `ordered_counter.hpp` (a `Counter` that keeps first-added order); BuildOptions is not needed: `from_csv` takes no options (`cli.load_stock` reads `base` only for its summary line, which comes with P8.1); parity: `StockFixture.*` loads `tests/fixtures/public/stock.csv` and compares all five ledgers in order with `load_stock.json` of robot and frog (bear has no stock): `PARITY|P2 stock|<case>|owned pieces of stock.csv|rows differing|0|0`, plus the loading note against the line Python prints; `stock.csv` joins `TEST_DATA_FILE_NAMES` of the Android runner; throw-away fuzz against the real Python loader, 6000 odd CSVs (quotes, CR / CRLF, BOM, blank lines, bad numbers, short rows): 0 differences in values, order, notes and the height-error text; three planted defects (no L pieces, quantity + 1, no side swap) fail the unit or parity tests; differences from Python on input no real file has: sizes beyond 32 bits, quantities of 9e18 or more, digit separators and non-ASCII spaces around a cell (ARCHITECTURE.md, "Stock"); cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (clang-tidy 18.1.3) and linux-sanitize with GCC 140/140, coverage of the new files from raw gcov: lines 97 % (stock.cpp) / 100 % (csv_reader.cpp), Android runner tests 10/10, source rules, ruff 0.16.9; Windows (user): windows-msvc (Release + Debug) 140/140, `report.py` 8 metrics all in tolerance, `make_stage_fixtures.py --check` up to date, Android runner tests 10/10; not run in the cloud: any macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools (23), the full Python suite |
| P2.3a | done | branch `cpp/p2-3a-numeric` | Opus (Opus 5.5) | new module `itb::numeric` (`src/numeric`, `include/itb/numeric`): `pairwise_sum` (`np.sum` of a float64 array as numpy 2.2 does it: identity 0.0, chunks of 8192 values, numpy's pairwise sum per chunk, as a loop; the one exact copy, needed by `stability._centre_of_cells_mm`), and plain `std`-based helpers with integer results: `floor_div` / `floor_mod` (Python `//` / `%`), `count_values` (`std::map`) / `bincount`, `convolve` (int32, constant 0 outside, odd kernels as weight taps; 2D = one layer); rule 5.1 "standard library first" (user, 2026-12-06): helpers are proven by unit tests, only exact copies get parity fixtures; `itb::unravel_index` in `grid.hpp`; only the calls the package makes (searched in `image_to_bricks`; `gaussian_filter` is not called: P2.3d anyway, user's decision); `cpp/tools/parity/numeric_fixtures.py` writes `parity_data/numeric/pairwise_sum*` (seeded `RandomState`, outputs of the pinned numpy), called by `make_stage_fixtures.py`, so `--check` covers it; parity `NumericFixture.PairwiseSumIsNumpysSumBitForBit`: `sums not bit-identical` 0; planted defects (block size 256, -0.0 identity, missing kernel flip, truncating division) fail the parity or unit tests; Python test `test_cpp_numeric_fixtures.py` 4/4; cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (clang-tidy 18.1.3), linux-sanitize with GCC 166/166, source rules, ruff 0.16.9, mypy; the first Windows `--check` showed two traps: inputs made with `standard_normal` / `np.power` had other bits on Windows (now integer draws + `np.ldexp`), and the pinned numpy 2.2.6 sums in chunks of 8192 where the cloud's 2.5.3 does not (C++ now chunks; the committed sums are the ones numpy 2.2.6 wrote on Windows); not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools (23), the real recording (no trimesh), the full Python suite |
| P2.3b | done | branch `cpp/p2-3b-label-morphology` | Opus (Opus 5.5) | `itb::numeric`: `Structure` (`structure.hpp`: odd sizes, symmetric cells as scipy's label demands; `cross_structure_2d` / `square_structure_2d` (one layer) / `face_structure_3d` / `cube_structure_3d`, `offset_cell`), `label` (`label.hpp`: flood fill from each new cell in C order, a list of cells to visit instead of recursion; gives scipy's numbers, which are the order of each region's first cell), `binary_dilation`, `binary_erosion` (border 0, iterations >= 1), `binary_fill_holes` (regions of the outside of the mask that do not reach the grid border, found with `label`) in `morphology.hpp`; `itb::ravel_index` in `grid.hpp`; the fixture reader reads int32; only the calls the package makes (grep of `image_to_bricks`: label 2D / 3D with default, 2D cross, 2D ones, 3D face, 3D ones; dilation iterations 1; erosion 2D cross and (1, 3, 3) cross, `border_value=0`, `iterations=max(1, shell)`; fill_holes default, 2D and 3D); rule 5.1: morphology and fill proven by unit tests only, `label` also by the fixture `parity_data/numeric/label.json` (36 seeded masks from integer draws, 2D up to 32 x 32, 3D up to 12^3, densities 5-85 %, every structure; scipy 1.18.1 = the pin), parity `NumericFixture.LabelNumbersTheRegionsAsScipyDoes`: `elements differing` 0; planted defect (scan in reverse C order) gives 2478 and fails two unit tests; throw-away fuzz of 4000 random masks against scipy 1.18.1 (all four functions, every structure, erosion iterations 1-3): 0 differences; Python test `test_cpp_numeric_fixtures.py` + 1 test (labels = scipy's labels of the recorded masks); cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (clang-tidy 18.1.3), linux-sanitize with GCC 203/203, raw gcov lines label 94 %, morphology 96 %, structure 98 % (the uncovered lines are throws), source rules, ruff 0.16.9, mypy; not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools (23), the full Python suite; `pairwise_sum` files left as committed (the cloud's numpy 2.5.3 sums differently) |
| P2.3c | done | branch `cpp/p2-3c-edt` | Opus (Opus 5.5) | `itb::numeric::distance_transform_edt_indices` (`distance_transform.hpp`): the indices of `ndimage.distance_transform_edt(mask, return_indices=True)` as `Grid3D<GridIndex>` (nearest cell outside the mask per cell), distances not computed; exact copy of scipy 1.18.1 `ni_morphology.c` (`_ComputeFT` / `_VoronoiFT`, Maurer et al.) without sampling: scipy's recursion over the axes is one pass along z, then y, then x (each line reads and writes only its own cells), so it runs as loops; float expressions in scipy's order; ties kept as scipy keeps them (the earlier candidate; across axes that is not the first cell in C order); a mask with no cell outside it is an `itb::Error` (scipy gives -1, the package never calls it so); `GridIndex` got `operator==`; grep of `image_to_bricks`: two calls (`colour_sampling.fill_from_nearest`, `color_cleanup.nearest_fill`), 3D, `return_indices=True` only, no `sampling`, distances unused; parity fixture `parity_data/numeric/distance_transform_edt.json` (36 seeded 3D masks from integer draws: 12 small up to 5^3, 12 up to 12^3, 12 mirrored along every axis; densities 5-97 %; 1771 of 3486 mask cells have 2+ equally near cells; about 85 KB of data in 73 files), parity `NumericFixture.DistanceTransformEdtChoosesTheNearestCellsScipyChooses`: `elements differing` 0; planted defect (on a tie take the later candidate) gives 3050 and fails three unit tests; throw-away fuzz against scipy 1.18.1: the final code on 6012 random and mirrored masks (about 3.2 million cells, incl. 12 masks of 30-60 cells per axis), earlier drafts on 11 000 more: 0 differences; Python test `test_cpp_numeric_fixtures.py` + 1 (indices = scipy's, share of tied cells >= 25 %); cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (clang-tidy 18.1.3), linux-sanitize with GCC 212/212, raw gcov lines distance_transform 97 %, source rules, ruff; not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools (23), the full Python suite; `pairwise_sum` files left as committed (the cloud's numpy 2.5.3 sums differently) |
| P2.3d | done | branch `cpp/p2-3d-gaussian` | Opus (Opus 5.5) | `itb::numeric::gaussian_filter` (`gaussian_filter.hpp`): `ndimage.gaussian_filter` of float64 grids, order 0, scope agreed with the user (2026-12-08): 2D (a grid of one layer, sigma 0 along z) and 3D, one sigma per axis, modes reflect / constant / nearest / mirror / wrap, `cval`, `truncate`, `radius`; plus `gaussian_radius`, `gaussian_kernel`; port of scipy 1.18.1 `_gaussian_kernel1d` (sum with `pairwise_sum`), `gaussian_filter` (axes z, y, x, each on the result before; sigma <= 1e-15 skipped), the symmetric branch of `NI_Correlate1D` and `NI_ExtendLine`; no call site in `image_to_bricks` (grep; user's decision 2026-12-06); **deviation D1 accepted (user, 2026-12-08)**: the weights use `std::exp`, numpy's `exp` differs in the last bit (Windows numpy 2.2.6 = UCRT, Linux AVX512 = SVML; glibc misses the correctly rounded value on 11 of 22 857 kernel arguments, SVML on 1036), so the parity tolerance is max abs error <= 1e-12 (`elements not bit-identical` printed as info); fixture `parity_data/numeric/gaussian_filter.json` (33 calls: 3 per mode and rank, 3 edge cases; values below 64 from integer draws + `np.ldexp`; sigmas giving radius 0 to 80, longer than the arrays; 66 files, 79 868 bytes by `du -cb`), parity `NumericFixture.GaussianFilterIsWithin1e12OfScipy`: cloud max abs error 7.1e-15, 84 of 4120 elements not bit-identical (cloud glibc against the outputs recorded on Windows); the first Windows build failed: MSVC's `std::array` iterator is not a pointer (`const auto* found = std::ranges::find(...)`), now a plain loop; planted defect (reflect extended as mirror): error 21.4, parity and one unit test fail; throw-away fuzz of the final code, 9000 random calls (~2.56 M elements) against scipy 1.18.1 run with the same `exp` (glibc): 0 not bit-identical, against plain scipy: error <= 5.4e-15 of the largest input; Python test `test_cpp_numeric_fixtures.py` + 1; cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (clang-tidy 18.1.3), linux-sanitize (GCC), linux-coverage 227/227, raw gcov lines gaussian_filter 99 %, source rules, ruff, mypy; not run in the cloud: any Windows, macOS, Android or iOS build, gcovr, Doxygen, gersemi, vulture, the pinned clang tools (23), the full Python suite; the recorded outputs are the Windows PC's (re-recorded there; 10 of 33 calls differ from the cloud's numpy 2.5.3); first CI run: clang-tidy 23 `cppcoreguidelines-pro-bounds-pointer-arithmetic` (`std::array::end() - n`, a pointer in libstdc++; now an index loop) and `--check` failed (CI's Linux numpy wrote 5 outputs with other last bits) -> user's choice: `--check` compares the gaussian outputs within 1e-12 (`fixture_compare.py`), the rest byte for byte; edge case single cell -> 1 x 3 x 1 line (a single cell's output equalled its input on one platform only, so the encoder stored it once there) |
| P2.4 | done | branch `cpp/p2-4-random` | Opus (Opus 5.5) | `itb::numeric` random replicas (`include/itb/numeric/random/`, `src/numeric/random/`, 4.5): `LegacyRandomState` (numpy `RandomState(seed).uniform`, `base/stand.py`; numpy's integer seeding is the constructor of `std::mt19937`), `PythonRandom` (CPython `random.Random(seed)`, `random()`, `choices(weights)[0]` as an index, `packing/joint_retile.py`; CPython's `init_by_array` of the words of abs(seed) handed to `std::mt19937` through a seed sequence), `random_double_53bit` (the 53-bit double of both), and `power_three_halves` (Python's `area ** 1.5` of joint_retile as `std::sqrt(area^3)`, correctly rounded; Python uses the platform's `pow`: glibc correct for 1 .. 1334, the package needs 1 .. 30; user's choice 2026-12-08 to add it now); grep of `image_to_bricks`: only these two call sites (OpenCV's RNG is P4.2); new check exception (5.6, user's yes 2026-12-08): `NOLINT(readability-identifier-naming)` on the seed sequence's `result_type`, the name the standard requires; fixture `parity_data/random/` (`random_fixtures.py`, called by `make_stage_fixtures.py`; ~460 KB in 29 files: the first 10 000 draws of numpy seeds 1 and 2^32 - 1 and of CPython seeds 7 and 2^40 + 3 (random() and choices with weights area ** 1.5), 100 draws of 4 and 5 more seeds (0, 7, 2^31, 12345 with other bounds; 0, -7, 2^32 - 1, 2^32, 2^64 - 1), `area ** 1.5` for 1 .. 30), parity `RandomFixture.*`: draws differing 0 (numpy uniform, CPython random, CPython choices), `area ** 1.5` values not bit-identical 0; planted defects (init_by_array without `+ j`, high part shifted by 6, `a * sqrt(a)`, `lower_bound`) fail the parity or the unit tests; CPython's `hi = n - 1` limit in `choices` is kept, but no real draw reaches it, so no test sees it; `count_not_bit_identical` moved to `tests/parity/metric.hpp`; Python fixture readers `read_stage_record` / `read_fixture_array` in `stage_encoding.py`, the fixture writer loop shared (`write_seeded_fixture_files` in `numeric_fixtures.py`); Python test `test_cpp_random_fixtures.py` 6/6 (checks `area ** 1.5` against the correctly rounded value on every platform of the Python CI); cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (clang-tidy 18.1.3), linux-sanitize (GCC), linux-coverage 253/253, raw gcov lines of the new files 91-100 % (the rest: a throw no caller reaches), source rules, ruff, mypy (only the known `palette_matching.py` stub error); not run in the cloud: any Windows, macOS, Android or iOS build (libc++ and MSVC must accept the seed sequence: CI), gcovr, Doxygen, gersemi, vulture, the pinned clang tools (23), the full Python suite |
| P2.5a | done | branch `cpp/p2-5a-lab-float` | Opus (Opus 5.5) | `itb::numeric` colour (`include/itb/numeric/colour/`, `src/numeric/colour/`, 4.3): `opencv_cube_root` / `opencv_power` (OpenCV's own softfloat `cbrt`, and `pow` with its `exp` / `log` and their tables, Apache-2.0), `opencv_srgb_to_linear` + `build_rgb_to_lab_table` (OpenCV's `applyGamma` and its 33^3 int16 Lab table), `OpenCvLabConverter::rgb_to_lab` (OpenCV's scalar `RGB2Lab_f` loop with fixed-point trilinear interpolation; the package passes images one pixel wide, so OpenCV never runs its SIMD loop); grep of `image_to_bricks`: three call sites (float RGB->Lab in `rgb_to_lab`, float Lab->RGB in `enhance_colors`, uint8 RGB->Lab in `denoise_voxel_colors`, reached only through the constant `USE_DENOISE = False`); E0 on every platform, no deviation; scope agreed with the user 2026-12-12 (all three paths, picosha2 now, half steps first as a full table, then 1 000 000 samples, split a / b, Windows `powf` script now); picosha2 v1.0.1 submodule (tests only for now); fixture reader reads float32; fixture `parity_data/colour/rgb_to_lab` (`colour_fixtures.py`, called by `make_stage_fixtures.py`, 99 KB in 3 files: sha256 of the 256^3 whole-colour table and of 1 000 000 half-step colours drawn with numpy `RandomState` (C++: `LegacyRandomState`; the full 511^3 table took 607 s in MSVC Debug, so samples, user 2026-12-12), 4096 seeded region means), parity `ColourFixture.*`: tables differing 0, sample sets differing 0, elements not bit-identical 0; planted defect (blue / red order of an XYZ row) fails the table and the half-step samples, not the region means; Python test `test_cpp_colour_fixtures.py` 5/5; cloud: linux-gcc / linux-clang (Release + Debug), clang-tidy 18.1.3 on the new files, linux-sanitize (GCC), linux-coverage 274/274 (raw gcov lines of the new files 97-100 %), source rules, ruff, mypy (only the known `palette_matching.py` stub error); colour tests 1.8 s Release, 17.6 s gcc Debug; PC: windows-msvc Release + Debug passed (first version); not run in the cloud: Windows, macOS, Android, iOS, gcovr, Doxygen, gersemi, vulture, clang-tidy 23 |
| P2.5b | done | branch `cpp/p2-5b-lab-inverse-bytes` | Opus (Opus 5.5) | `OpenCvLabConverter::lab_to_rgb` (OpenCV's scalar `Lab2RGBfloat` loop; one pixel per row, the SIMD loop differs on 9 265 916 of the 2^24 boosted colours) with `build_linear_to_srgb_spline` (`applyInvGamma` with `opencv_power`, `splineBuild` in float: `opencv_spline`), `OpenCvByteLabConverter::rgb_to_lab` (OpenCV's `RGB2Lab_b`: `sRGBGammaTab_b`, `LabCbrtTab_b`, fixed-point coefficients, `CV_DESCALE` as `floor_div`), D65 and the matrices in `opencv_colour_constants.hpp`; scope agreed with the user 2026-12-13; E0 on every platform, no deviation (cv2's bits on all 2^24 colours of both paths before the tests); fixtures `colour/lab_to_rgb` (sha256 of the Lab of the 2^24 whole colours with a, b x float32(1.3), sha256 of 1 000 000 `RandomState` Lab colours incl. out of gamut and L outside 0 .. 100, 360 edge colours) and `colour/rgb_to_lab_bytes` (sha256 of all 2^24 colours); Python test checks that `enhance_colors` / `denoise_voxel_colors` call OpenCV with the tool's shape (`mock.patch.object`); planted defects (spline, matrix order, one cube-root entry, `L < 8`, call shape) each fail a test; cloud: linux-gcc / linux-clang (Release + Debug), linux-sanitize (GCC), linux-coverage 299/299, clang-tidy 18.1.3 on the changed files, source rules, ruff, mypy, vulture; colour tests 5 s Release, 55 s gcc Debug; not run in the cloud: Windows, macOS, Android, iOS, clang-tidy 23, gersemi, gcovr, Doxygen, `--check` |
| Gate P2 | done | `main` `7698991`; branch `cpp/gate-p2` | Opus (Opus 5.5) | CI green on `main` (run 50527963528, read from the GitHub API): every P2 replica E0 against its fixtures on Windows x64, Linux x86_64 + arm64, macOS x86_64, the Android x86_64 emulator and the iOS x86_64 simulator, `gaussian_filter` <= 1e-12 (D1); macOS / Android arm64 and the iOS device are compiled only; 24 metrics (23 ok, 1 info) on linux-gcc; fixed in the gate PR (user's yes 2026-12-19): the gaussian metric skipped a NaN difference (`std::max`) and did not count a differing size (planted NaN: old code passed, new fails), CI writes the parity report of every test run into the job summary (it showed no metrics before: ctest prints failed tests only), the R3 test prints its C++ hash, docs (4.2.1 rows, ARCHITECTURE); moved to P8.2: a list of expected metrics, the stock loading note (copied by hand into the test); progress re-estimated (STATUS) |
| P3.1a | done | #57, `main` `b0056c7`; branch `cpp/p3-1a-glb-loading` | Sonnet (Sonnet 5.5) | `itb::mesh::load_mesh` reads what `trimesh.load(process=False)` + `load_mesh` give: the first mesh of the scene (nodes reached from the scene only, trimesh's order) with its node transform in float64 (`node_transform.*`: matrix or translation / rotation / scale, trimesh's quaternion normalisation and 1e-8 identity rules; `transform.*`: `multiply` and `apply_transform` with `std::fma` after the first product, because numpy's BLAS adds the products fused; winding reversed for a mirror), vertex colours (u8 RGB / RGBA, only without a material, as trimesh), UV (V = 1 - v in float32) and base colour factor / PNG texture of the material (`texture.*`, stb_image PNG only, 8-bit; JPEG, 16-bit and WebP rejected, user 2026-12-20); node JSON read with nlohmann (`gltf_json.*`, private) because cgltf keeps float32; types in `triangle_mesh.hpp`; stb_image is the one dependency pinned to a commit (it has no release tags; user's exception 2026-12-20); fixtures: robot / frog / bear (recorded) and `parity_data/mesh/` (12 synthetic GLB files + Python output, `mesh_fixtures.py`, called by `make_stage_fixtures.py`); parity `MeshFixture.*` (vertices bit for bit, faces, colours, coordinates, material), no deviation; rotate and scale are P3.1b; cloud: unit 73 + parity 7 with gcc (mini build, project flags, `-Werror`), all 12 synthetic cases and the three golden models bit-identical to Python (cloud numpy), clang-tidy 18.1.3, source rules, `test_cpp_mesh_fixtures.py` 8/8 (real trimesh 5.2.2 source, stubbed `stock`); not run in the cloud: MSVC, macOS, Android, iOS, the pinned clang tools, gcovr, Doxygen, gersemi, the real recording on numpy 2.2.6, the full Python suite |
| P3.1b | done | #58, `main` `3f41a8f`; branch `cpp/p3-1b-rotate-scale` | Sonnet (Sonnet 5.5) | `itb::mesh::rotate_mesh` (about the centroid from `compute_centroid`: trimesh's area-weighted `np.average`, pairwise denominator, X then Y then Z, matrices built as trimesh's `rotation_matrix` with the fused order of `np.dot`) and `scale_mesh` (larger horizontal extent to the target studs, Z stretch `STUD_MM / PLATE_MM`, moved to the origin), files `centroid.*`, `rotation_matrix.*`, `mesh_edits.*`; deviation D2 (user 2026-12-20): `std::sin` / `std::cos`, tolerance 1e-9 mm for angles that are not multiples of 90 degrees, DEVIATIONS.md entry D2 written by Opus (2026-12-21); validation added for invalid inputs (non-finite angle, target below 1, zero extent, no triangles); fixtures `parity_data/mesh_edits/` and `mesh_rotation/` (`mesh_edit_fixtures.py`), golden rotate / scale for robot, frog and bear; cloud: unit 312 + parity 73, all bit-identical with cloud numpy; fixtures recorded on the PC; C++ CI green on `main` (run 50678112166) |
| P3.2a | done | #60, `main` `5e9e3c5`, C++ CI run 50876844808; branch `cpp/p3-2a-voxelize-surface` | Opus (Opus 5.5) | trimesh's `voxelized(pitch).fill()`: `itb::mesh::subdivide_to_size` (`subdivide.hpp`: trimesh 5.2.2's shared-midpoint version, max edge pitch / 2, at most 10 rounds else `itb::Error`; templates for 1, 2 and 3 cut sides, the 2-cut diagonal by squared length with `<=`; edges sorted instead of numpy's row-hash order, which only renumbers midpoints), `voxelize_subdivide` (vertices -> `round(v / pitch)` half to even, unused vertices included) and `fill_voxel_holes` (`numeric::binary_fill_holes`, face neighbours) in `voxel_matrix.hpp`; `VoxelMatrix` keeps trimesh's [x, y, z] axis order (user's yes 2026-12-21); checks for invalid inputs (pitch, no vertices, non-finite or far vertex, missing vertex index, matrix too large; user's yes 2026-12-21); scope split P3.2a / P3.2b (user 2026-12-21); no deviation (E0); golden: the fine matrix and origin of robot, frog, bear from `voxelize_mesh.json`'s mesh equal `downsample_voxels.json`'s input (no new golden recording); synthetic `parity_data/voxels/` (`voxel_fixtures.py`, 18 cases, about 710 KB): counts and canonical triangle corners after subdividing, surface matrix, origin, filled matrix, the 11-round refusal; parity `VoxelFixture.*` 88 metrics, all 0; planted defects caught: `<` for `<=`, `std::round`, one-cut winding, cube fill, `>=` for the edge limit (needed the new case `edge_exactly_half_pitch`); cloud: unit 333 + parity 76 (gcc Release), linux-sanitize (gcc) unit 333 + `VoxelFixture` 3/3, clang-tidy and clang-format of `requirements-dev.in` on a clang database, source rules, ruff, mypy, vulture, `test_cpp_voxel_fixtures.py` 6/6 with numpy, scipy and trimesh of `requirements.in`; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| P3.2b | done | #61, `main` `e0a81d2`, C++ CI run 50892599722; branch `cpp/p3-2b-voxelize-downsample` | Opus (Opus 5.5) | `itb::mesh::reconnect_pieces` (`reconnect.hpp`: `_reconnect`, `_join_two_pieces`, `_path_to_target` on trimesh's [x, y, z]: pieces labelled in C order, the first allowed piece with two or more kept pieces, the biggest piece (higher label on a tie) searched breadth-first from all its cells in `FACE_STEPS` order, `MAX_RECONNECT_ROUNDS`), `downsample_voxels` (`downsample.hpp`: coarse index `rint((origin + i * fine_pitch) / pitch)`, counts compared as float64 with `t * N^3`, the early returns, the thin rule with the cube dilation, the box with `min(box_threshold, thin_threshold)`), `voxelize_mesh`, `hollow_to_shell` (Python `voxels_to_lego_units` with `hollow=True`), `surface_mask` (`voxelize.hpp`: `VoxelizedMesh` with the fine cell count), core `clip_cell_range` (`cell_range.hpp`: Python slice bounds of `--voxel-box`), private `cell_index.hpp` shared with `voxel_matrix.cpp` (refactor only); checks for invalid inputs (pitch, ratio rounding to 0 or above 2^17, a cell too far out; user's yes 2026-12-21, no DEVIATIONS entry); one PR (user 2026-12-21); no deviation (E0); golden: `downsample_voxels.json`, `voxelize_mesh.json`, `voxels_to_lego_units.json`, `surface_mask.json` of robot, frog, bear; synthetic `parity_data/voxel_grids/` (`voxel_grid_fixtures.py`, 52 cases, about 80 KB): seeded reconnect grids, counts exactly on each threshold, every early return and box bound, half-cell ties, a decimal pitch, an empty grid, `voxelize_mesh` with supersample 1 and 3, shells -1 to 3, surfaces; parity `VoxelGridFixture.*` 99 metrics, all 0; shared parity helpers `grid_checks.hpp`, `Fixture::function`, `read_voxel_options`; planted defects caught (STATUS.md, P3.2b); cloud: unit 358 + parity 81 (gcc and clang Release, gcc Debug), linux-sanitize (gcc) the new tests, clang-tidy and clang-format of `requirements-dev.in` on a clang database, source rules, ruff, mypy, vulture, `test_cpp_voxel_grid_fixtures.py` 9/9 with the libraries of `requirements.in`; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| P3.3 | done | #62, `main` `ddabf9e`, C++ CI run 51395558509; branch `cpp/p3-3-shape-edits` | Opus (Opus 5.6) | user's override of 2.6 (2026-12-21, "yes, go on opus"; the table asks for Sonnet); `itb::mesh`: `thicken_thin`, `widen_joints`, `thicken_sheets` (`thin_parts.hpp`), `add_prop` (`prop.hpp`), `drop_cells_in_boxes` (`drop_cells.hpp`), `ground_overhangs` with the list of its fills (`ground_overhangs.hpp`), private `filled_cells.hpp`; the layer range of `thicken_thin` / `widen_joints` is compared as plain numbers, every other box range is a Python slice (`clip_cell_range`); `fix_gaps_and_pinholes` moved to P4.3 and the printed lines with `format_box` to P8.1 (user's yes 2026-12-21); a post more than twice as wide as the grid is an `itb::Error` (Python: IndexError; user's yes); E0, no deviation; fixture `parity_data/shape_edits/` (`shape_edit_fixtures.py`: 77 cases, 171 files, 113 KB), parity `ShapeEditFixture.*` 116 metrics, all 0, incl. `ground_overhangs` of the golden robot; planted defects caught (STATUS.md, P3.3); one PR (user: no split), 381 lines of library code without comments; cloud: unit 383 + parity 83 (gcc and clang Release), linux-sanitize (gcc) the new tests, clang-tidy and clang-format of `requirements-dev.in` on a clang database, source rules, gersemi, ruff, mypy, vulture, `test_cpp_shape_edit_fixtures.py` 8/8 with the libraries of `requirements.in`; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| Gate P3 | done | #63, `main` `d765768`, C++ CI run 51408249011 (result not checked, user 2026-12-23); branch `cpp/gate-p3` | Opus (Opus 5.5) | CI green on `main` at `ddabf9e` (run 51395558509, read from the GitHub API: 16 of 16 jobs success): the voxel grids of robot, frog and bear E0 on Windows x64, Linux x86_64 + arm64, macOS x86_64, the Android x86_64 emulator and the iOS x86_64 simulator (macOS / Android arm64 and the iOS device compiled only); every stage from the GLB file to the shell compared with tolerance 0 on Python's recorded input, and the recorded stages chain (the fixture writer stores an array once by its sha256, so each stage's input is the file of the previous output); added in the gate PR (user's yes 2026-12-23): `VoxelChainFixture.TheGlbFileGivesTheVoxelGridsOfTheGoldenBuilds` runs load, rotate, scale, `voxelize_mesh`, `ground_overhangs`, `surface_mask` and the shell in C++ on its own outputs, 18 metric lines all 0, 5 planted defects fail it; scope: the P4.3 fixes of `fix_gaps_and_pinholes` (`open_gaps`, `fill_pinholes`, `join_corners`) are on in robot and bear but change no cell there (the recorded grids show it), so C++ covers the golden voxel grids, not every option; no deviation |
| CI1 | done | branch `cpp/fx1-fixture-packing` (PR #64, C++ CI run #115) | Sonnet (Sonnet 5.5) | CI speed (section 6, "CI speed"): the C++ CI run on a PR takes 9 min 39 s, before 17 to 23 min; Release only on the desktop jobs (Debug stays in linux-coverage), iOS simulator x86_64 only (workflow override, preset unchanged), ccache on Linux and Android (not macOS), iOS and Android on every PR, `cpp-passed` requires every job the `changes` filter selected and the others skipped, Python `ci.yml` skips its steps for PRs with only docs or C++ files; job times before and after: [STATUS.md, "CI1 CI speed"](STATUS.md#ci1-ci-speed-sonnet-55-2026-12-23) |
| FX1 | done | branch `cpp/fx1-fixture-packing` | Sonnet (Sonnet 5.5) | `parity_data` 937 -> 46 files: per folder `cases.json` (all cases, an index of the arrays) + `arrays.<n>.bin` (raw arrays, at most 1 MiB each), GLB files, the three model files and `option_defaults.json` stay files (`fixture_pack.py`, ARCHITECTURE.md "Parity fixtures"); `--check` per case and array with the D1 / D2 tolerances by array name; C++ `Fixture(folder, case_name)`; same 439 metric lines, 224 cases and 921 arrays equal byte for byte (cloud), planted defects fail in all 12 folders; clang-tidy 23 and clang-format 23 clean; the PC recording and CI (MSVC, macOS, Android, iOS) are the user's and CI's (STATUS.md, "FX1 fixture packing") |
| P4.1a | done | #65, `main` `c2ce460`; branch `cpp/p4-1a-closest-point` | Opus (Opus 5.5) | new module `itb::colours` (`src/colours`, `include/itb/colours`): `closest_point_on_triangle` (trimesh 5.2.2 `triangles.closest_point`, its region order and `tol.zero` = 1e-13, the collapsed-triangle branch first), `barycentric_weights` (`barycentric` of `colour_sampling.py`, whose `np.dot` became plain products added from the left because OpenBLAS's `ddot` depends on the CPU, user 2026-12-24), `NearestTriangleFinder` (proxy triangles every n-th up to 300 000, centres in numpy's order, the 16 nearest by nanoflann v1.10.0, new submodule); **deviation D3 accepted (user, 2026-12-24)**: equal squared distances ordered by proxy number (cKDTree's order depends on `std::nth_element` of the library scipy was built with); fixture `parity_data/colour_sampling/` (`colour_sampling_fixtures.py`, 12 cases: lattice, unstructured (integer draws scaled by `np.ldexp`), collapsed and zero-limit triangles, the determinant limit, a tie lattice, a seeded cloud, repeated triangles, fewer triangles than candidates), parity `ColourSamplingFixture.EveryCaseGivesPythonsResult`: values not bit-identical 0, lists differing 0; golden robot, frog and bear: sampled RGB the same under any tie order (DEVIATIONS.md D3); planted defects (STATUS.md, P4.1a); Python test `test_cpp_colour_sampling_fixtures.py` 8/8 (fixtures also written under another OpenBLAS kernel); cloud: linux-gcc and linux-clang Release 486/486, linux-sanitize (gcc) the new tests, clang-tidy 23.1.7 and clang-format 23.1.5 on the new files, Doxygen 1.9.8, gersemi, source rules, ruff, mypy; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| P4.1b | done | #66, `main` `74a72d8`; branch `cpp/p4-1b-colour-lookup` | Opus (Opus 5.5) | `itb::colours`: `MeshColours` (`mesh_colours.hpp`: texture pixel times the float32 baseColorFactor / 255, the 0-or-1 factor scaled by 255 as Python does, `np.mod` wrap incl. a tiny negative to 1.0, vertex colours blended in float64 from the left, uint8 truncation), `face_sample_points`, `sample_surface_rgb` (`surface_sampling.hpp`: best distance per cell kept as float32 and compared in float64, the first of equal distances, D3 candidates; a mesh of one triangle is an `itb::Error`, as Python's IndexError), `fill_from_nearest` (template, EDT indices of P2.3c) and `fill_missing_data` (`fill_from_nearest.hpp`); kernel check first (user's request): `uv.T @ bary` differs under the AVX-512 kernel, so colour_sampling.py `colour_at` adds with `_sum_of_products` (user's decision 2026-12-24); E0, no new deviation; fixture `parity_data/surface_colours/` (`surface_colour_fixtures.py`: 25 cases incl. texture seams and wrap-to-one points, an equal-distance box, a float32-rounding cell, a decimal frame, `--missing-rgb` on and past the limit, fills), `_sample_surface_rgb` added to `RECORDED_FUNCTIONS` (golden robot, frog, bear; the k-d tree stored as its point count); parity `SurfaceColourFixture.*`: all metrics 0, golden sampled colours 0 cells differing; planted defects (STATUS.md, P4.1b); Python test `test_cpp_surface_colour_fixtures.py` 13/13 (fixtures also written under the Nehalem kernel), suite 85/85; cloud: linux-gcc and linux-clang Release 410 unit + 93 parity, linux-sanitize (gcc) the new tests, clang-tidy 23.1.7 and clang-format 23.1.5 on the new files, Doxygen 1.9.8, gersemi, source rules, ruff, mypy, vulture; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| P4.2 | done | #67, `main` `ea036b1`; branch `cpp/p4-2-palette-matching` | Opus (Opus 5.5) | one PR (user, 2026-12-24: no split); `itb::numeric::opencv_kmeans` (`opencv_kmeans.hpp`: OpenCV 5.1.0 `kmeans` with `KMEANS_PP_CENTERS`: criteria clamps, k-means++ with 3 trials and the float blocks of 8, `normL2Sqr_` scalar loop, empty-cluster refill, `cv::sum`'s blocks of 4, the best attempt by `<`; fewer than 2 points, a bad K or a non-finite feature is an `itb::Error`) and `OpenCvRng` (`random/opencv_rng.hpp`: multiply-with-carry, seed 0 as all ones, `next_double`); `itb::colours`: `ciede2000`, `PaletteMatcher` (`palette_lab.hpp`: palette Lab, `rgb_to_lab`, `nearest_colour_id`), `enhance_colours`, `cluster_to_lego`, `map_regions_to_lego` (`palette_matching.hpp`); Python changed (user's decision card 2026-12-24 "Fix Python, accept D4"): `enhance_colors` power in float64 rounded to float32, `cluster_to_lego` argsort `kind="stable"`; deviation D4 (CIEDE2000 distances within 1e-5, ids E0); validation gap closed first (user's request): public golden case `textured_robot` (`make_textured_fixture.py`: a textured robot whose texel depends on the last bit of the barycentric sum; it fails at P4.1a's barycentric change, `fa93607` vs `c2ce460`), a missing local golden case fails outside GitHub Actions, CLAUDE.md rule to run the local case after every Python pipeline change; fixture `parity_data/palette_matching/` (`palette_fixtures.py`, 43 cases, 236 KB), `enhance_colors` and `cluster_to_lego` added to `RECORDED_FUNCTIONS`, new golden pack `textured_robot/` (3.4 MB; colour stages only, `COLOUR_ONLY_CASES`); `--check` accepts the CIEDE2000 arrays within 1e-5 relative (D4); parity `PaletteFixture.*` 64 metrics, all 0 but D4's; `docs/cpp_port/PORTABLE_NUMERICS.md` (user's request); cloud: linux-gcc Release unit 432 + parity 95, linux-sanitize (gcc) the new tests, clang-tidy 23.1.7 and clang-format 23.1.5 on a clang database, Doxygen 1.9.8, gersemi, source rules, ruff, mypy, vulture, `test_cpp_palette_fixtures.py` 8/8, `python tests/run_all.py`, the local golden case; not run: MSVC, macOS, Android, iOS, linux-clang, the recording on the PC |
| P4.3a | done | #68, `main` `e724a1a`; branch `cpp/p4-3a-gap-fixes` | Opus (Opus 5.5) | P4.3 split in three PRs (user, 2026-12-24: P4.3a gap fixes, P4.3b colour clean-up, P4.3c hand edits); `itb::colours`: `open_gaps` (`gap_spurs.hpp`), `fill_pinholes` (`pinholes.hpp`), `join_corners` (`corner_joins.hpp`), `fix_gaps_and_pinholes` (`gap_fixes.hpp`, from P3.3; in `itb::colours` because it colours the new cells with `fill_from_nearest`; the printed lines come with P8.1), private `cell_grid.hpp`; no Python change; E0, no deviation; kernel check first (user's request): `make_stage_fixtures.py --check` under the default and the Nehalem kernel, only the known `mesh/parent_child` and `mesh_edits/no_rotation` differ under Nehalem; fixture `parity_data/gap_fixes/` (`gap_fix_fixtures.py`: 88 cases, 132 KB: spurs at the edges and with cells above or below, holes on and over the limit, an untouched line of sight, corner steps on the slab edge and the part limit, ties, seeded grids and thin sheets, the whole fix with every option, drop boxes and colours), parity `GapFixFixture.*` 184 metrics, all 0, incl. the stage `fix_gaps_and_pinholes` of every golden build; 25 planted defects caught; `test_cpp_gap_fix_fixtures.py` 7/7 (also under Nehalem); cloud: linux-gcc and linux-clang Release unit 442 + parity 97, linux-sanitize (gcc) the new tests, clang-tidy 23.1.7 and clang-format 23.1.5 on a clang database, Doxygen 1.9.8, gersemi, source rules, ruff, mypy, vulture, `python tests/run_all.py` (all but the local golden case, whose files are on the PC only; no Python pipeline change); 576 lines of library code without comments; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| P4.3b | done | #69, `main` `c741d65`; branch `cpp/p4-3b-colour-cleanup` | Opus (Opus 5.5) | `itb::colours`: `despeckle`, `neutral_enclaves`, `dark_enclaves` (`colour_cleanup.hpp`; float32 `std::hypot` palette chroma as numpy), `snap_all`, `clear_strays`, `part_outline` (`trim_snap.hpp`), `smooth_lego_colours`, `absorb_small_colour_regions`, `recolour_from_neighbours`, `apply_colour_aliases` (the region overrides of `apply_color_overrides` not ported: the pipeline passes none), `hand_painted_mask`, `apply_automatic_colour_cleanup` (`surface_cleanup.hpp`), `trim_ring_mask`, `snap_trim_to_rings` (`trim_rings.hpp`), private `cell_masks.hpp`; `denoise_voxel_colors` and `unify_layer_regions` not ported (off by module constants); no Python change (the float32 `np.hypot` chroma: nearest palette colour 13.53 against the limit 12, user's yes 2026-12-25); E0, no deviation; kernel check first (default and Nehalem: only the known `mesh/parent_child` and `mesh_edits/no_rotation` differ under Nehalem); fixture `parity_data/colour_cleanup/` (`colour_cleanup_fixtures.py` + `colour_cleanup_scenes.py`: 159 cases, 304 KB) and 8 new recorded functions in the golden packs (+12 to +54 KB each); parity `ColourCleanupFixture.*` 328 metric lines, all 0; 30 planted defects, 29 caught, the 30th cannot act (STATUS.md); cloud: linux-gcc and linux-clang Release unit 460 + parity 99, linux-sanitize (gcc) unit + new parity, clang-tidy 23.1.7, clang-format 23.1.5, Doxygen 1.9.8, gersemi, source rules, ruff, mypy, vulture, `run_all.py` (all but the local golden case); 1210 lines of library code without comments; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| P4.3c | done | #70, `main` `e95c1d4`; branch `cpp/p4-3c-hand-edits` | Opus (Opus 5.5) | Python fix first (user's yes 2026-12-25): `fur_ovals.band_index` in exact integers (doubled offsets and sizes, `math.isqrt`) instead of float64 `np.hypot` (the platform's libm; 6440 of 4 034 400 cells of boxes up to 40 x 40 lie exactly on a band edge): the same bands for all of them, regression test with a `hypot` one ulp low (fails before the fix), `run_all.py` 88/88 and the local golden case identical; `itb::colours`: `front_axes`, `band_index`, `apply_front_ovals` (`fur_ovals.hpp`), `apply_paints`, `paint_front_ovals`, `finish_colours` (`_finish_colours` of colour_sampling.py; `hand_edits.hpp`), `back_direction`, `carve_cape_gap` (`cape_carve.hpp`); printed lines and the carve's debug picture not ported (P7 / P8.1); E0, no deviation; kernel check first (user's request): `make_stage_fixtures.py --check` under the default kernel and Nehalem, before porting and with the new fixtures: only the known `mesh/parent_child` and `mesh_edits/no_rotation` differ under Nehalem; fixture `parity_data/hand_edits/` (`hand_edit_fixtures.py`: 83 cases, 227 KB by `du -cb`, seeded `randint` figures and block scenes, no float draws) and the stage `_finish_colours` recorded in the golden packs; parity `HandEditFixture.*` 133 metric lines, all 0; 28 planted defects, 26 caught, 2 cannot act (rim `>=` and the band cap: no cell lies exactly on the rim); `test_cpp_hand_edit_fixtures.py` 7/7 (also under Nehalem); cloud: linux-gcc and linux-clang Release unit 474 + parity 101, linux-sanitize (gcc) unit + parity, clang-tidy 23.1.7 and clang-format 23.1.5 (clang database, `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`), Doxygen 1.9.8 (also with the anonymous namespaces and the new tests: every helper has `@param` / `@return`), gersemi, ruff, mypy, vulture, `run_all.py` (all but the local golden case, run separately before); 514 lines of library code without comments; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| Gate P4 | done | #71, `main` `30d348e`; branch `cpp/gate-p4` | Opus (Opus 5.5) | CI on `main` at `e95c1d4` (P4.3c, #70) green on the user's word (2026-12-25; read from the API: 19 of 20 check runs success, ios-simulator still running); the parity report of each desktop, Android and iOS job goes to its job summary (`report.py`), locally 1243 metrics, 779 of them "P4 colours", 0 outside tolerance; kernel check before any change: `make_stage_fixtures.py --check` up to date under the default kernel, under `OPENBLAS_CORETYPE=Nehalem` only the known `mesh/parent_child` and `mesh_edits/no_rotation`; new test-only `ColourChainFixture` (`colour_chain_fixture_test.cpp`): the colour steps of `build_model` chained in C++ on their own outputs from the GLB file for robot, frog, bear and textured_robot, 20 metric lines, all 0, plus a negative test of its guard; shared golden helpers moved to `tests/parity/golden_build.*` (also used by `VoxelChainFixture`); planted defects 22, 15 caught, the 7 others cannot act on the goldens (checked on the recorded stages); no Python change; STATUS.md, "Gate P4 review" |
| FX2 | done | #72, `main` `d78d014`; branch `cpp/fx2-compact-fixture-json` | Sonnet (Sonnet 5.5) | the `cases.json` of the 19 packs written compactly (`compact_json.py`, ARCHITECTURE.md "Parity fixtures"): shapes and number lists on one line, an object that fits in 120 characters (a brick, an array entry) on one line; 104 396 -> 21 622 lines, 1 592 101 -> 1 135 312 bytes; parsed JSON, blobs, the 1243 `PARITY|` lines and the report unchanged; `--check` green (default kernel; Nehalem: the two known files); the three model files untouched (STATUS.md, "FX2 compact fixture JSON") |
| P5.1 | done | #73, `main` `239dd2b`; branch `cpp/p5-1-layer-packer` | Opus (Opus 5.5) | new module `itb::packing` (`src/packing`, `include/itb/packing`): `pack_layer_staggered` (without and with a stock: `LayerBelow`, `PackStyle`, `StockUse` with `BuyRule` and `FallbackColour`), `brick_band`, `harmonize_bands` (returns the count Python prints; the line itself is P8.1) in `layer_packer.hpp`; the ledger half of `Stock` in `itb` (`stock_ledger.hpp`: `free_pieces`, `is_available`, `colour_has_stock`, `any_owned_colour`, `sizes_with` without the cache, `take_piece`; `Stock::used`); E0, no deviation (scores are multiples of 0.5, exact in double); fixture `parity_data/layer_packer/` (`layer_packer_fixtures.py`, `layer_packer_scenes.py`: 163 cases, 2 248 lines, synthetic layers for every style, stock rule and fallback, every layer of robot, frog and bear packed over the layer below in one case per model that names the golden pack and `stock.csv` instead of copying them, robot also with the public stock under each buy rule; 321 033 bytes by `du -cb`; `MAX_PACK_LINES` 4 100 in `test_cpp_compact_json.py`), parity `LayerPackerFixture.*` 387 metrics, all 0; 30 of 31 Python mutants (the last cannot change a result) and 17 planted C++ defects caught (STATUS.md, P5.1); cloud: ctest 593/593 (clang Release), linux-sanitize (gcc) of the new tests, clang-tidy 23 and clang-format 23 on a clang database, Doxygen 1.9.8, gersemi, source rules, ruff, mypy, vulture, `make_stage_fixtures.py --check` up to date (numpy of `requirements.txt`), `test_cpp_layer_packer_fixtures.py` 11/11; not run: MSVC, macOS, Android, iOS, the recording on the PC |
| P5.2 | done | #74, `main` `9afdb65`; branch `cpp/p5-2-assembly-placement` | Opus (Opus 5.5) | new module `itb::analysis` (`analyse_graph`: contacts in Python's dict order, Tarjan bridges, components); in `itb::packing`: `Assembly` (add, remove, grow, log and rollback, contact graph, stock give and take), `score`, `score_drop`, `find_issues`, `to_plates` (`structural_score.hpp`), `RetileSetting`, `is_not_worse`, the figure packing (`FigurePacker`, `pack_figure`, `packing_colours`; stand = P6); `OrderedCounter::erase`, `give_piece`; E0, no deviation; fixtures `parity_data/placement/` (23 cases, 348 lines) and `parity_data/assembly/` (10 cases, 348 lines; golden cases name the pack, 60-step seeded edit scripts), 640 647 bytes; parity 236 metric lines, all 0; ctest 634/634 (clang, gcc), clang-tidy 23, Doxygen 1.9.8, ruff, mypy, vulture (STATUS.md, P5.2) |
| P5.3 | done | #75, `main` `1ea5a0f`; branch `cpp/p5-3-joint-retile-tie-repair` | Opus (Opus 5.5) | in `itb::numeric`: `PythonSet` (`python_set.hpp`: CPython's set order for ints and tuples of ints, `set(frozenset)` copies, `python_hash`, `python_tuple_hash`); in `itb::packing`: `sample_tilings`, `colour_tiling`, `RetileJob` (`joint_retile.hpp`), `repair` (`tie_repair.hpp`: ties, growth into the fill cells, the recolouring pass, the joint re-tiling, dropping loose groups, re-merging plate stacks; without `cleanup_small`, which is P5.4 and throws); `owned_used`, `need_total`, `Assembly::is_filled`; E0, no deviation; fixture `parity_data/tie_repair/` (30 cases, 568 lines, 513 775 bytes: golden cases name the pack and `stock.csv`, four seeded scenes where an ordering detail decides the result, tilings, set orders); parity 222 metric lines, all 0; every planted defect that can change a result is caught; ctest 653/653 (clang, gcc), clang-tidy 23, Doxygen 1.9.8, ruff, mypy, vulture (STATUS.md, P5.3) |
| P5.4 | done | #76, `main` `c57dd27`; branch `cpp/p5-4-anchor-merge-cleanup` | Opus (Opus 5.5) | in `itb`: `Stud`, `piece_cells`, `owner_grid` (`piece_cells.hpp`); `itb::analysis::build_contacts`; `PythonSet::update` (`set_a | set_b`); in `itb::packing`: `anchor_floating_pieces`, `enumerate_tilings`, `anchor_sizes` (`anchor_floating.hpp`), `merge_plates` (`merge_plates.hpp`), `cleanup` (`cleanup.hpp`, private `cleanup_tiling.hpp`), the passes `anchor_floating`, `merge_neighbour_plates` and `stability_score` (`repair_passes.hpp`); `repair` runs `cleanup_small` (the P5.3 switch-off removed from the tie_repair fixtures and test); E0, no deviation; fixtures `parity_data/anchor_merge/` (29 cases, 423 lines, 625 263 bytes: golden cases name their tie_repair case, six seeded block scenes, two size orders) and `parity_data/tie_repair/` (32 cases, 624 lines, 507 803 bytes, two clean-up block scenes added); parity 178 + 242 metric lines, all 0; planted defects caught but those that cannot change a result and three clean-up details no scene of 250 seeds reaches (STATUS.md, P5.4); ctest 665/665 (gcc, clang), clang-tidy 23, Doxygen 1.9.8, ruff, mypy, vulture |
| SP1 | done | #77, `main` `96a8a49`; branch `cpp/speed-step` | Sonnet (Sonnet 5.5) | speed step: fixture tool 96 s -> 46 s (cases of tie_repair and anchor_merge built in parallel, `parallel_jobs.py`), the tie_repair fixture test 183 s -> about 50 s and the anchor_merge one 32 s -> about 12 s (cases built once per test file), `Assembly._link` without `np.unique`, linux-tidy ccache, macOS Intel job x86_64 only; same fixture bytes, same tests (STATUS.md, "Speed step") |
| P5.5 | done | #78, `main` `941995b`; branch `cpp/p5-5-l-pieces-accents` | Opus (Opus 5.5) | in `itb`: `Stock::l_used`, `take_brick`, `give_brick`, `l_free`, `l_any_colour` (`stock_ledger.hpp`; `owned_used` / `need_total` count L pieces; the assembly's stock follows L pieces), `plate_origin`, `front_stud` (`front_stud.hpp`); in `itb::packing`: `find_l_candidates`, `l_demand`, `use_l_pieces` (`l_pieces.hpp`), the pass `swap_in_l_pieces` (`repair_passes.hpp`), `apply_accents` (`accents.hpp`), `find_mergeable_footprint`, `apply_merge` (`accent_merge.hpp`); E0, no deviation; fixture `parity_data/l_accents/` (36 cases, 697 lines, 459 917 bytes: 22 L cases name their anchor_merge case, 8 accent cases name their L case, two seeded L block scenes, four merge scenes); parity 250 metric lines, all 0; every planted defect that can change a result is caught; ctest 684/684 (gcc, clang), clang-tidy 23, Doxygen 1.9.8, ruff, mypy, vulture (STATUS.md, P5.5) |
| Gate P5 | done | merged to `main` (user, 2026-12-26; CI assumed green by the user; #79, merge commit not read yet); branch `cpp/gate-p5` | Opus (Opus 5.5) | P5.5 merged before the gate (#78, `main` `941995b`, read from GitHub); its PR's CI: 20 of 20 check runs success (ios-simulator 18 min 16 s); new test-only `PackingChainFixture` (`packing_chain_fixture_test.cpp`): `optimize_brick_placement` as a whole and then `apply_accents`, chained in C++ on its own outputs (figure packing, Python's stand pieces (P6), repair, anchoring, merging, L pieces, accents) for robot, frog, bear (cells from the golden packs, stand from the tie_repair pack) and the 8 option sets of `run_diff.py` / `run_diff_extra.py` (new pack `parity_data/packing_chain/`, `packing_chain_fixtures.py`: 8 cases, 305 lines, only the changed settings); 47 metric lines (pieces as a set and in order, ledgers, grid), all 0; a hand-built base (P6) is refused (negative test); planted defects 21, 14 caught, the 7 others cannot act on these builds (4 checked in Python); test helper fix: `write_stock_ledgers` now writes `l_used`; the L ledger helpers moved to `packing_checks`; no Python pipeline change; STATUS.md, "Gate P5 review" |
| P6.1-P6.3 | done | merged (#80, `main` `2e75898`); branch `cpp/p6-1-base-stand` | Sonnet (Sonnet 5.5) | new module `itb::base` (`cpp/src/base`): `stand` (`add_base`, `base_visibility`, `base_zone_map` with the RandomState waves, `StandGrids`), `base_pieces` (`pack_base_with_plates` 16 pack variants and 20 retile variants, `pack_layered_base_with_report`, `place_hand_built_base`, `place_stand`, `loose_base_pieces`), `base_packer` (`pack_layered_base`, scan orders, `bridged_fraction`), `base_ties` (`requirements`, `tie_candidates`, `choose_ties`, `pack_tie_layer`), `base_layout` (`choose_placement`, `untied_seams`, `register_special_pieces`, `reimpose`), `base_fill` (`refill_base_layer`, `fill_base_from_spare`); `Plane<T>` (`plane.hpp`); `python_tuple_hash_of_hashes` (CPython order of the set in `_bought_sizes`); `FigurePacker` accessors; the P5 chain test now places the C++ stand (`place_stand`) and checks base fill; new pack `parity_data/base_layout/` (3 cases, 76 lines), `packing_chain` pack got `filled_base` / `used_filled`; phase "P6 base": stand pieces (robot, frog, bear, 8 option sets), stand layers, base fill, layouts, all metric lines 0; left to P6.4 (done there): `choose_base_margin` (needs `stability_check`) and the tip angle of the hand-built base (`place_hand_built_base` took it as a function); the `--base-layout` CSV reader is not ported (options carry the parsed layout), P8.1 |
| P6.4 | done | branch `cpp/p6-4-stability` | Opus (Opus 5.5) | `itb::analysis`: `stability_check` (centre of mass, support hull, nearest edge, tip angle, extra margin), `stability_rows` (contacts, weak joints, single-stud footings), `qhull_2d_edges`: our own port of qhull 2020.2's 2-D build as scipy 1.18 runs it (`i Qt`), the same edges in the same order with the same equations, bit for bit (checked on about 80 000 point sets against scipy, 0 differing); `choose_base_margin` (`itb::base`); `place_hand_built_base` and `place_stand` use the real tip angle; `PackingChainFixture` runs a hand-built base (9th option set, the refusal test removed); `stability_score` of `l_pieces` uses `single_stud_footings`; new pack `parity_data/stability/` (8 cases, 396 lines); phase "P6 stability" 38 metric lines, "P6 base" 8 margin lines and 12 hand-built lines, all 0 (tip angle relative error <= 2e-12); qhull's licence in `cpp/src/analysis/qhull_COPYING.txt`; no Python pipeline change (STATUS.md, P6.4) |
| P6.5 | done | #82, `main` `89cdd89`; branch `cpp/p6-5-build-order` | Sonnet (Sonnet 5.5) | `itb::analysis`: `plan_build`, `find_hanging_groups`, `find_unsupported_pieces`, `is_blocked_from_above`, `empty_build` and the queries of `Build` / `SubAssembly` (`build_order.hpp`, `hanging_groups.hpp`; pieces are named by their index in the caller's list), `allocate_owned_pieces`, `ownership_by_layer`, `count_complete_layers_from_bottom` (`owned_layers.hpp`); `itb::l_key` (`stock_ledger.hpp`, was private); E0, no deviation; new pack `parity_data/build_order/` (21 cases, 467 lines, 67 kB: robot, frog, bear and the 9 option sets of the P5 chain by name, 9 scenes; only the plan and the owned layers are stored, in columns); phase "P6 build order" 258 metric lines, all 0; planted defects: 20, 18 caught, 2 cannot act; ctest 741/741 (gcc, clang); clang-tidy 23 clean; left out: the owned-layers CSV (`write_ownership_csv` prints the layers' names, P7.1); no Python pipeline change (STATUS.md, P6.5) |
| Gate P6 | done | branch `cpp/gate-p6` | Opus (Opus 5.5) | P6.5 merged before the gate (#82, `main` `89cdd89`, the user's word and the clone); new module `itb::pipeline` (`cpp/src/pipeline`): `build_model` (`build_model.hpp`, `BuildInput`; the steps of pipeline.py in its order: load, turn when a turn is set, scale, voxelise, shape edits, colours of the solid grid, the prop's colour, the cape gap, `fix_gaps_and_pinholes`, hollowing, the stand with the automatic margin, packing, front, accents, base fill) and `optimize_brick_placement` (`placement.hpp`; above `packing` and `base`, which it calls both); `assign_voxel_colours` (`itb::colours`, `voxel_colours.hpp`, with region growing for `--color-groups 0`); `fill_base_from_spare_pieces` (`itb::base`, `base_fill.hpp`); new parity test `FullBuildFixture` (`full_build_fixture_test.cpp`): robot, frog, bear built from their GLB file with the recorded settings and stock, the model file byte for byte the committed `build_model.model.json`, and the stock after the build; phase "P6 model" 5 metric lines, all 0; `compare_builds.py --stock` compares the stock report too (new `tests/test_cpp_compare_builds.py`, 4 tests), and gives fingerprint, inventory and stock report equal on the three C++ model files; planted defects 25, 19 caught, 6 cannot act on the goldens; no fixture change, no Python pipeline change; Reel R4 after the gate (user); STATUS.md, "Gate P6 review" |
| P7.1 | done | #94, `main` `d084721`; branch `cpp/p7-1-csv-writers` | Sonnet (Sonnet 5.5) | new module `itb::instructions` (`cpp/src/instructions`): `CsvText` (Python `csv.writer` rules: quote only when needed, CR LF, `""` for a row of one empty cell), `inventory_csv_text` (`export_inventory_csv`), `report_rows`, `stock_report_csv_text`, `buy_list_csv_text` (`Stock.rows` / `write_report`), `ownership_csv_text` (`write_ownership_csv`, the layer name comes in as a function; the PDF's names come with P7.4), `write_text_file` (binary, no line end changed); `itb::recount_stock` (`stock_ledger.hpp`, `Stock.recount`); E0, no deviation, no Python pipeline change; no new fixture pack (FX2): the three golden model files give the inventory (robot, frog, bear), the stock report and the buy list (robot, frog, public stock) and are compared with `tests/fixtures/public/<case>.expected_*.csv` after LF normalising, new committed files `robot.expected_buy_list.csv` (875 B) and `frog.expected_buy_list.csv` (436 B), written by Python's `Stock.write_report` and guarded by the new `tests/test_cpp_csv_writers_fixtures.py` (2 tests); phase "P7 CSV" 7 metric lines, all 0; the written files are also checked to keep CR LF; 16 unit tests, whose expected texts come from the Python package for one scene (13 pieces, base, L pieces, a colour outside the palette, a rectangle and an L piece of one size in the report); planted defects: 27, all caught (6 by the unit tests only: no golden build quotes a cell, writes an owned-layers file or reads a ledger twice); cloud: gcc 13 `-Werror` with the project's warnings, clang-tidy 18 and clang-format 18 clean on the new files (the pinned 23 not available), ruff, gtest 1.14 and nlohmann json 3.11 from the distribution; not run: the whole ctest suite, MSVC, macOS, Android, iOS, Doxygen (STATUS.md, P7.1) |
| P7.2 | done | #95, `main` `223c10c`; branch `cpp/p7-2-raster` | Sonnet (Sonnet 5.5) | `itb::instructions`: `RgbImage` (8-bit RGB, clipped drawing, `blend_pixel`, `paste`, `pixel_position_of` = Pillow's cut toward zero; `rgb_image.hpp`), `draw_rectangle` / `BoxStyle`, `draw_line` (thin: Bresenham with Pillow's tie rule; wide: Pillow's four-corner polygon), `draw_polyline` (round corners as a disc), `fill_polygon` (even-odd, Pillow's rounding, single-precision crossings) (`drawing.hpp`), `Font` / `TextBox` (`measure` = `textbbox`, `draw`; stb_truetype, UTF-8, kerning, `text.hpp`), `encode_png` / `write_png` (stb_image_write, `png_writer.hpp`), `write_binary_file`; new third-party target `itb::stb_drawing`; the font `cpp/assets/fonts/DejaVuSans.ttf` + its licence (the tests read it through `ITB_FONT_DIR`; the Android preset and `run_android_tests.py` put it on the device); E2, no deviation, no Python pipeline change; no fixture pack (FX2): the expected pictures are 13 small texts drawn by Pillow in `drawing_test.cpp`; throw-away fuzz against Pillow 13.0 (about 5000 random cases): thin and wide lines, the rectangles of the pictures, and the polygons of the isometric views and cell outlines (vertical / horizontal edges, 2:1 slopes): 0 differing; random polygons: 88 % identical (1.8 pixels per differing case); wide closed polylines: width 3 identical, width 4 differs by 2.5 pixels in the corners; text boxes within 1 pixel of Pillow's for 60 text / size pairs; unit tests 52 (gcc, clang, ASan + UBSan); planted defects: 28 tried, 27 caught, see STATUS.md; not run: MSVC, macOS, Android, iOS, the whole ctest suite (STATUS.md, P7.2) |
| P7.3 | done | #96, `main` `275697f`; branch `cpp/p7-3-views` | Sonnet (Sonnet 5.5) | `itb::instructions`: `view_sides` (`FigureSide`, `side_vector`, `figure_left_vector`, `screen_right_vector`, `diagonal_view_name`), `piece_colours` (`colour_rgb`, `hex_to_rgb`), `elevation` (`colour_cube`, `project_nearest`, `render_view`, `save_elevations`), `iso_render` (`iso_render` of a `VoxelScene`, `side_by_side`, `grid_2x2`), `layer_map` (frame, stud grid, FRONT arrow, rectangles, L pieces, hold marks, sub-assembly pieces, `layer_map`), `layer_below` (hatched ghost layer, dashed outlines), `map_legend`, `build_maps` (`BuildMapContext`, `shown_region`, `draw_build_layer_map`); pieces are named by their index in the caller's list (Python: `id(piece)`); E2, no Python pipeline change; changes to P7.2 (found by the L pieces of the maps): `fill_polygon` missed the rows of a concave corner next to a horizontal edge (an L piece: 300 of 300 random U shapes wrong, now 0 of 300), and `Font::advance_width` (the unrounded advance, Python's `getlength`, for the legend wrap); deviations: the title and numbers of an elevation view are DejaVu 10 px (Python: Pillow's default font), an iso view without an outline colour draws no line even with piece ids (Python: white), iso corners and depth ties can differ in the last bit of a float (numpy's BLAS matmul is not bit-reproducible; about 10 % of random small scenes differ in 1 to 30 edge pixels); fixtures (FX2): no pack, the expected pictures are small texts written by Pillow inside the unit tests, plus `parity_data/views/robot_picture_sizes.txt` (51 lines, 1.2 KB: the sizes of the four views and 45 layer maps of the golden robot; `cpp/tools/parity/view_fixtures.py`, `test_cpp_view_fixtures.py` 5/5, parity `ViewFixture.*`: all 51 sizes equal); throw-away fuzz against Pillow 13.0: elevation views 0 of 700 differ outside the text, layer maps (hold, sub-assembly, ghost layer, legend) 0 of 2200, polygons 0 of 1500 (L, U, diamonds, boxes); unit tests 49 new + 2 added to P7.2 files (90 with the parity test), gcc, clang, ASan + UBSan; planted defects 18 tried, 18 caught (one needed a new test row); clang-tidy 23.1.7 on the library and its headers, clang-format 23.1.5, Doxygen 1.9.8, source rules, ruff; not run: MSVC, macOS, Android, iOS, the whole ctest suite, the Windows recording (STATUS.md, P7.3) |
| P7.4 | done | #97, `main` `7a134c8`; branch `cpp/p7-4-step-pictures` | Opus (Opus 5.5) | step pictures (the PDF moved to P7.5, the `--debug` images dropped; user, 2026-12-29); `itb::instructions`: `all_pieces`, `cells_covered_by_pieces`, `cells_coloured_by_pieces`, `piece_numbers_by_cell` (numbers = position in the given list + 1), `faded_in_single_precision` (numpy's float32 fade), `faded_except_layer`, `cells_without_later_subassemblies`, `SceneCut` / `cut_shape` / `cut_cells` / `cut_scene` (`scene_cells.hpp`), `layer_label`, `layer_name` (`layer_names.hpp`), `NamedPicture`, `outlined_iso_view`, `map_region`, `build_layer_pictures`, `isometric_view_names`, `model_scene`, `isometric_view_pictures`, `cumulative_layer_scene`, `cumulative_layer_pictures`, `write_pictures` (`step_pictures.hpp`), `footprint_region`, `is_inline`, `inline_step_labels`, `step_title`, `subassembly_step_scene`, `subassembly_pictures` (`subassembly_pictures.hpp`); `DEFAULT_ISO_OUTLINE` in `iso_render.hpp`; E0 for file names, sizes and scenes, E2 for pixels, no deviation, no Python pipeline change; fixtures (FX2): no pack, one new text file `parity_data/views/robot_step_pictures.txt` (154 lines, 7.1 KB: path, width, height and for the 66 isometric pictures a 16-hex sha256 of the scene; `cpp/tools/parity/step_picture_fixtures.py`, `tests/test_cpp_step_picture_fixtures.py` 5/5), parity `StepPictureFixture.*` 2 tests, equal on the first run; throw-away pixel compare against Pillow (DejaVu): all 650 pictures of robot, frog and bear, 0 differ outside the text; unit tests 30 new (+ 2 parity); planted defects 26, 25 caught, 1 cannot act (float32 and double fades agree on all 256 values); `test_cpp_view_fixtures.py` got its missing runner (it ran no test since P7.3); ctest 900/900 gcc and clang, ASan + UBSan, clang-tidy 23.1.7 on the library and the tests, clang-format 23.1.5, Doxygen 1.9.8, gersemi, ruff, mypy; not run: MSVC, macOS, Android, iOS (STATUS.md, P7.4) |
| P7.5 | done | #98, `main` `3822cbd`; branch `cpp/p7-5-instruction-pdf` | Opus (Opus 5.5) | the instruction PDF with libharu v2.4.6 and zlib v1.4 (submodules, `itb::haru`, `itb::zlib`, libharu's own `hpdf_config.h` in `cpp/third_party/libharu_config`); `itb::instructions`: reportlab's layout ported (`flowables.hpp`: `Paragraph` / `ParagraphLayout` (`paragraph.hpp`, Helvetica metrics `pdf_fonts.hpp`), `Spacer`, `Table` (text cells, backgrounds, reportlab's line commands, split by rows with `_splitLineCmds`), `BlockRow`, `Picture`, `PageBreak`, `KeepTogether`; `lay_out_pages` = `SimpleDocTemplate` with one frame (`page_flow.hpp`); `PdfPage` items (`pdf_page.hpp`)), the pages (`parts_table.hpp`, `instruction_notes.hpp` incl. `describe_build_plan`, `layer_pages.hpp`, `subassembly_pages.hpp`, `instruction_pdf.hpp`: cover with the DejaVu Sans credit, parts list with Own / Buy, layer and sub-assembly pages, add-later and hold notes) and `write_pdf` (`pdf_writer.hpp`, libharu); Python change (user, 2026-12-30): every picture is drawn with the repository's DejaVu Sans (no fallback), the font moved to `assets/fonts` at the repository root, and the Python PDF carries the same credit; E2 met and more: page count, every text, line, box and picture of every page equal to reportlab's (coordinates to 0.01 pt) on robot (73 pages), frog (157) and bear (64), `pdftotext` text identical; fixtures (FX2): one text file `parity_data/views/instruction_pdf_pages.txt` (138 lines, 5 KB: per page the count and a 16-hex sha256 of each kind of record; `cpp/tools/parity/pdf_page_fixtures.py`, `tests/test_cpp_pdf_page_fixtures.py` 8/8), parity `PdfPageFixture.*` 2 tests; unit tests 23 new; no recursion (block types do not nest, sub-assembly pages use a work stack); checks in STATUS.md (P7.5) |
| Gate P7 | done | branch `cpp/gate-p7` | Opus (Opus 5.5) | user's visual yes on the bear (2026-12-30, "looks good"; Windows run: CSV identical, 145 pictures, 64 PDF pages, equal at E0 / E2); P7.1-P7.5 merged (#94-#98, `main` `3822cbd`); new test program `itb_golden_outputs` (`cpp/tests/gate`, `<build>/tools`, not in cross builds): a golden case built with `itb::pipeline::build_model`, then every file `run_pipeline` writes in P7's scope with Python's names (inventory, owned layers, stock report, buy list, layer maps, sub-assembly pictures, isometric, step and flat views, PDF); the recorded-build helpers became the library `itb_golden_builds` (shared with the parity tests); `cpp/tools/parity/side_by_side.py` (+ `side_by_side_pictures.py`) runs `model_to_bricks.py` and the program on one case and writes a new folder: both builds, one review picture per pair (Python left, C++ middle, differing pixels right), every PDF page rendered by PDFium (new dev pin `pypdfium2`), `summary.txt` and `index.html`; nothing committed (FX2); cloud results: CSVs E0 (bear 1, robot 4, frog 4 files identical), pictures E2 (same files and sizes: bear 145, robot 154, frog 355; differing pixels only in the text, stb_truetype vs FreeType), PDF E2 (bear 64 pages, same text on every page); `tests/test_cpp_side_by_side.py` 15/15; ctest 926/926; checks in STATUS.md (Gate P7); Reel R5 material in REEL_LOG.md |
| FX3 | not started | | Sonnet | remove the cyclic dependencies between the static libraries (`analysis`, `core`, `numeric`, ...), after stage P6, done inside CL1 (user, 2026-12-30); see "No cyclic library dependencies (FX3)" |
| CL1 | not started | | Sonnet | clean-up before P8.1 (user, 2026-12-30): FX3 and the refactor-only findings of the Gate P7 review; see "Clean-up before P8 (CL1)" |
| M0.1 | not started | | Opus | Part B, tracked in MODEL_PLAN.md |

Allowed states: `not started`, `in progress`, `done`, `blocked (see Notes)`. Model: the model that did the step
(see 2.6).

---

## 1. Goal and scope

**Goal:** a C++ version of the **3D model -> bricks** step (`model_to_bricks.py` and the `image_to_bricks/` package
without `images_to_model/`). It builds with CMake on **Windows, Linux, macOS, Android and iOS**, is clean from the
first commit (warnings are errors, strict clang-tidy, tests, coverage), and gives **the same build as Python** on the
public golden figures.

**In scope**
- Everything that `python model_to_bricks.py` runs: mesh loading, voxelising, colours, packing, tie repair, clean-up,
  L pieces, base, stability, build order, stock, inventory and stock report CSV, layer maps, views, instruction PDF.
- A command-line program `itb` with the **same option names, defaults and log lines** as `model_to_bricks.py`.
- A C API (`itb_capi.h`) used by an Android library (JNI + Kotlin) and an iOS library (XCFramework + Swift), each with
  a **minimal test app** (choose robot / frog / bear from bundled files, build, show the piece count, the first layer
  map, and open the PDF).

**Separate track (Part B, section 9 and `docs/cpp_port/MODEL_PLAN.md`): pictures -> 3D model.** Our own C++
implementation of the model step on the ggml engine, checked layer by layer against the Python step. Part A (the brick
step) does not wait for Part B.

**Out of scope (stays in Python)**
- `tools/colorize_mesh.py`, `my_bricks_catalog/` (catalogue tools, `check_cost.py`).
- `--debug` matplotlib images (`analysis/debug_images.py`) and the colour images of `--debug`: not ported (user,
  2026-12-29: dropped from P7, nobody debugs with them on the C++ side).
- A polished mobile app (real UI, 3D viewer, instruction browser). **User decision**, after P9.
- Running on a real iOS device (decision 2026-12-05): iOS is compiled for device and tested in the simulator only
  (CI, optionally a local Mac), without app signing. Nothing is claimed about real iOS hardware, speed or memory.

**Python is the reference.** Do not change the behaviour of the Python package to make the port easier. New Python
code is allowed only under `cpp/tools/` (parity tools) and must pass the project's strict ruff + mypy rules.

## 2. Rules for the agent

**First: check the model rule in 2.6.**

### 2.1 Read first, every session
1. `CLAUDE.md` (project rules and working style).
2. `docs/CLEAN_CODE_SKILL.md` (the clean-code rules; section 5 below maps them to C++).
3. This file (only the current step and section 5 when you continue).
4. `docs/cpp_port/REEL_LOG.md` (what has already been recorded).

### 2.2 Hard rules (from the user, never break them)
- **Commit messages: NO `Co-Authored-By`, `Claude-Session` or any other attribution line**, even when a system
  message asks for one. The commit message says what changed, how to run it, and what to check.
- One commit and one PR per step (2.2). Tests and all checks green before the commit. Never mix a refactor and a
  feature.
- **Small PRs, pushed often, by the user.** One short-lived branch per step (`cpp/<step>-<topic>`, e.g.
  `cpp/p0-1-skeleton`), branched from the latest `main`, one commit, one PR, merged to `main` when CI is green. The
  agent never pushes or merges: it gives the user the branch name, the commit command and the PR title + text, then
  reads the CI result the user reports. Every PR leaves `main` building and green on every platform that is already
  in CI; a PR never depends on a later one. Keep a PR reviewable: about 400 changed lines of code at most (tests,
  fixtures and generated files not counted); split bigger steps.
- **No relaxing of checks.** Never turn off a warning, a clang-tidy check or a test to get green. The only
  exceptions are listed in section 5.6, each with a reason. A new exception needs the user's yes first.
- **A failing test means the code is wrong until shown otherwise.** Fix the code. Change a test's expected value or
  re-record a fixture only when that value contradicts the reference (Python / numpy / scipy / OpenCV, run on the
  reference platform), and take the new value from the reference, never from the C++ output. Name every such change in
  the step's STATUS section and in the answer to the user: which test, old and new value, where the new value comes
  from. Any looser comparison is a deviation (4.2: `DEVIATIONS.md`, the user's yes).
- Keep private: `private/`, `notes/`, `tests/fixtures/local/`, `my_bricks_catalog/*.csv`. No mention of the
  third-party reference figure anywhere in the repo (use robot / frog / bear only).
- Model-specific values are options, never code.
- Deterministic output: every random choice uses a seeded generator, and the same command gives the same result on
  every platform.

### 2.3 Where you work
- **The user's machines:**
  - **Windows PC: main development.** The user commits and pushes here. Every step must build and pass on Windows:
    CI's `windows-msvc` job (Release + Debug, parity report in its summary) is that check (user, 2026-12-23). Ask
    for a local run only when it is a must: recording fixtures from Python (they come from the PC only), `--check`
    after a recording, and fixing an MSVC failure that needs quick turns. Say why when you ask.
  - **Linux: GitHub CI** (user's decision 2026-12-03). CI runs `linux-gcc`, `linux-clang`, and from P0.4 on
    `linux-tidy`, `linux-sanitize` and `linux-coverage`. A step needs no run on the user's Linux machine.
  - **Linux machine with an NVIDIA GPU: only for what CI cannot do:** GPU jobs (CUDA, Vulkan on the desktop, the
    Python model step and its recorder for MODEL_PLAN), speed measurements, and failures specific to that machine.
    When a step needs it, say why and give its commands separately, in the order to run them.
- **Cloud session with the device tools** (as in the Python refactor): keep a git copy in the cloud, build and test
  Linux there, write changed files directly into the project folder on the user's PC
  (device_commit_files with `expectedMtimeMs` from a fresh stage; new files without it), then re-stage and `cmp`
  every file (`tr -d '\r'` first, the PC checks files out with CRLF). Give the user one `git add ...` +
  `git commit -m "..."` per step, plus the commands to run first.
- **Claude Code on the PC**: build and test Windows locally, commit on the step branch; the user pushes.
- The device tools **cannot write `.github/*` or `.pre-commit-config.yaml`**. Write those files to
  `notes/cpp_port/` with the same relative path but without the leading dot (`notes/cpp_port/github/`,
  `notes/cpp_port/pre-commit-config.yaml`: the tools block those names in every folder) and ask the user to copy
  them.
- The cloud has no Windows, macOS, Android or iOS toolchain: those builds are checked by CI after the user pushes,
  or by the user on their machines. Say which platforms you could not check yourself.

### 2.4 When to stop and ask the user
- A gate (end of each phase) fails and you cannot fix it within the time box written in the step.
- Exact parity with Python looks impossible for an algorithm (see 4.3). Write what you found to
  `docs/cpp_port/DEVIATIONS.md` first, then ask.
- Anything needs a new dependency that is not in section 3.3, a new check exception, a licence question, or a
  change to the Python package.
- Apple signing, a real phone, or anything that needs the user's accounts.

### 2.5 After every step
1. Build + all tests green (at least the Linux presets in the cloud; list which presets and platforms were not
   checked).
2. Update the Status table.
3. Add a line to `docs/cpp_port/REEL_LOG.md` when the step is a reel moment (section 7) or produced an error worth
   showing.
4. Update `docs/cpp_port/ARCHITECTURE.md`: the section of every changed module, and the module diagram and table at
   the top ("Modules") when the step adds, removes or renames a module, a test program or a platform.
5. Give the user: the files changed, the commands that must run on the PC (only the must-haves of 2.3: recording,
   `--check`, `pre-commit run --all-files`; no local build or test run otherwise, CI's `windows-msvc` job checks
   them), the branch + commit command, the PR title + text (Linux is checked by CI on that PR), commands for the Linux GPU
   machine only when the step needs it (2.3), and the next step with its required model (2.6). Short answer.
6. Update `docs/cpp_port/STATUS.md` (public: the step's section, decisions, State) and, only for private notes,
   `private/project_docs/cpp_port_status_private.md` (git-ignored, never committed). Never the claude.ai Project.
7. When a check (mostly CI: clang-tidy 23, MSVC, libc++, Doxygen, vulture) failed on something the step's own checks
   did not catch, add the trap and the way to avoid it to `docs/cpp_port/CHECK_LESSONS.md` in the same PR.

### 2.6 Which model does which step (HARD REQUIREMENT)
Some steps need exact replicas of numeric libraries or careful design; others are setup work. Each step has one
required model:

| Model | Steps |
|---|---|
| **Sonnet** | P0.1-P0.7, P0 checks bite, P1.1-P1.4, P2.1, P2.2, P3.1, P3.3, P6 (except stability), P7.1-P7.3, P8.1, P8.3, P9.1-P9.4, P10, CI1, FX1, FX2, FX3; MODEL_PLAN M3, M8 |
| **Opus** | P2.3-P2.5 (SciPy, random and OpenCV replicas), P3.2 (voxelising), P4.1-P4.3 (colours, k-means), P5 (all packing steps), P6 stability, P7.4 (step pictures, PLAN said PDF), P7.5 (PDF), P8.2 (full parity), every gate review (end of each phase), every entry in `DEVIATIONS.md`; MODEL_PLAN M0-M2, M4-M7, M9 |

Rules:
1. **Before any other action in a step,** compare your own model (the model name your system information gives you)
   with the table. If it is not the required model, **stop**: do not read further, change no file, and answer only:
   "Step <id> needs <model>; this conversation runs <your model>. Start a new conversation with <model>."
2. If you cannot tell which model you are, stop the same way and ask.
3. A step missing from the table: stop and ask which model it needs, then add it to the table in that step's commit.
4. Only the user can override, in the chat, for one step ("use <model> for <step> anyway"). Record the override in
   the Status table's Notes.
5. At the end of every step, name the next step and its required model in the answer to the user.

---

## 3. Target layout and toolchain

### 3.1 Folder layout (new top-level folder `cpp/` in this repo)

```
cpp/
  CMakeLists.txt              top level: project(), options, add_subdirectory(...)
  CMakePresets.json           every platform and check as a preset (section 3.4)
  .clang-format  .clang-tidy  .clangd
  cmake/
    ItbCompilerWarnings.cmake   itb_set_warnings(target): the warning flags of 5.2 as errors
    ItbFloatingPoint.cmake      itb_set_float_rules(target): no FMA contraction, no fast-math (4.4)
    ItbSanitizers.cmake         ASan + UBSan for the sanitize preset
    ItbCoverage.cmake           gcov flags + gcovr target for the coverage preset
    ItbStaticAnalysis.cmake     CMAKE_CXX_CLANG_TIDY for the tidy preset
    ItbThirdParty.cmake         adds third_party/ targets as SYSTEM (their warnings never fail our build)
    ItbModule.cmake             itb_add_module(name SOURCES ... DEPENDS ...): one call per library module
  third_party/                 git submodules, pinned to release tags (3.3)
  include/itb/                 public headers, one folder per module (mirrors the Python packages)
  src/
    core/        consts (palette), grid (Grid3D<T>, [z, y, x]), model (PlacedBrick, LegoModel), options, stock, log
    numeric/     replicas of the numpy / scipy / OpenCV functions we use (4.2), random replicas (4.5)
    mesh/        glb_loading, rotate/scale, voxelize, shape_edits, drop_cells, ground_overhangs
    colours/     colour_sampling, palette_matching, kmeans, surface_cleanup, the single rules, hand_edits, cape_carve
    packing/     layer_packer, placement, assembly, joint_retile, tie_repair, retile_setting, anchor_floating,
                 merge_plates, cleanup, l_pieces, accents, accent_merge
    base/        stand, base_pieces, base_packer, base_layout, base_ties, base_fill
    analysis/    stability, build_order
    instructions/ raster (software renderer + text), fast_render, elevation, build_maps, owned_layers,
                 instruction_parts, subassembly_pages, outputs (CSV, PNG, PDF), view_sides
    pipeline/    build_model: the named steps, same order as image_to_bricks/pipeline.py
    capi/        itb_capi.h / .cpp: the C API for Android and iOS (6.1)
  apps/itb/      the command-line program (CLI11), same options as model_to_bricks.py
  platforms/
    android/     Gradle project: library module (JNI + Kotlin wrapper) + test app
    ios/         Swift package wrapping the XCFramework + test app (generated with CMake, Xcode generator)
  tests/
    unit/        GoogleTest, one file per module, synthetic data
    parity/      GoogleTest tests that read Python stage fixtures (4.1)
    parity_data/ the stage fixtures, generated by cpp/tools/parity, committed (each file < 1 MB)
    golden/      end-to-end tests on robot / frog / bear
  tools/
    parity/      Python: make_stage_fixtures.py, compare_builds.py, compare_logs.py
    check_source_rules.py      file length, NOLINT reasons, banned patterns (5.5)
docs/cpp_port/                 PLAN.md (this file), REEL_LOG.md, DEVIATIONS.md, ARCHITECTURE.md
assets/fonts/DejaVuSans.ttf    + its licence file, at the repository root (Python and C++ draw with it; identical
                               pictures on every platform: finding 11)
```

Names: `.gitignore` already ignores `build/`, `lib/`, `target/` and `*.so`: never name a source folder `lib` or
`build`. Build trees go to `cpp/build/<preset>/` (ignored).

### 3.2 What to take from CrossPlatformVstHost, and what to do better
Source: the sibling project CrossPlatformVstHost (read its `VstHost_VisualC++/CMakeLists.txt`,
`modules/CMakeLists.txt`, `cmake/andorid_toolchain.cmake`, `.github/workflows/*.yml`, `VstHost_Android/`).

Keep:
- One CMake target per module, each in its own folder with its own `CMakeLists.txt`; third-party code in a separate
  folder with its own, weaker warning level.
- Dependencies as **git submodules** pinned to tags; Dependabot keeps them up to date.
- GoogleTest; tests run in CI on every desktop platform; **gcovr with `fail-under-line`** in the Linux job.
- CI split into **reusable workflows per platform** (`workflow_call`) called from one main workflow.
- Android: NDK build per ABI in CI, then the Gradle project's `connectedCheck` on an emulator
  (`reactivecircus/android-emulator-runner`, KVM enabled).
- macOS: arm64 (`macos-latest`) and Intel (`macos-15-intel`) runners. Since 2026-12-04 the arm64 job is commented out
  (too few runners, user's decision) and `ubuntu-24.04-arm` runs the tests on arm64; turn it on again by gate P8.
- Dependency check job, Doxygen docs.

Do better (and do not copy these):
- `elseif (UNIX AND !${ANDROID_BUILD})` is not valid CMake logic (`!` is not an operator), so the warning flags do not
  apply where intended. Use **one `itb_set_warnings(target)` function** applied to every own target, never
  directory-wide `add_compile_options` and never `CMAKE_CXX_FLAGS` edits.
- `-Werror -Wextra` without `-Wall` / `-Wpedantic` / conversion warnings is too weak: use the full list in 5.2.
- Android through a custom `ANDROID_BUILD` flag and an `ANDROID_NDK_PATH` env variable: use **CMake presets with the
  NDK's own toolchain file** (`$env{ANDROID_NDK_HOME}/build/cmake/android.toolchain.cmake`) instead.
- Hard-coded `-j 8`, `cd` chains and copying test data with POST_BUILD commands: use `cmake --build --preset X` and
  `ctest --preset X`, and give tests their data path through a compile definition.
- clang-tidy commented out in CI: here it runs on every push and **fails on any finding**.
- Only build 64-bit Android ABIs (`arm64-v8a`, `x86_64`); 32-bit is not needed for a new app.
- No iOS in VstHost: add it (6.3).

### 3.3 Toolchain and dependencies
Check the newest stable version of each at P0.1 and pin it; write the chosen versions into
`docs/cpp_port/ARCHITECTURE.md`.

| Item | Version rule |
|---|---|
| C++ standard | C++20 (`std::span`, `std::format`, concepts). If `std::format` fails on one platform in P0, stop and ask. |
| CMake | >= 3.28, presets schema 6 |
| Windows | Visual Studio 2022 or newer, MSVC, x64 |
| Linux | GCC 13+ and Clang 17+ (both in CI) |
| macOS | Apple Clang (Xcode 16+), arm64 + x86_64 |
| Android | NDK LTS (r27c or newer LTS), minSdk 28 (as VstHost), Gradle + AGP current stable, Kotlin |
| iOS | Xcode 16+, deployment target 16.3 (`std::format` formats floating point through `std::to_chars`, which Apple's libc++ has from iOS 16.3; user's yes 2026-12-05), CMake Xcode generator, `CMAKE_SYSTEM_NAME=iOS` |
| clang-format, clang-tidy | pinned through `requirements-dev.in` (PyPI wheels `clang-format`, `clang-tidy`), so Dependabot updates them like the Python tools |
| gersemi (CMake formatter) | pinned in `requirements-dev.in` |

Third-party libraries (all licences are compatible with GPL-3.0-or-later; list each in `THIRD_PARTY_NOTICES.md`):

| Library | Use | Licence |
|---|---|---|
| googletest | tests | BSD-3 |
| cgltf | read GLB (nodes, transforms, vertex colours, UVs, base colour texture) | MIT |
| stb (stb_image, stb_image_write, stb_truetype) | texture decode, PNG output, text | MIT / public domain |
| nanoflann | k-d tree (replaces scipy cKDTree) | BSD-2 |
| CLI11 | command line | BSD-3 |
| nlohmann/json | stage fixtures, options JSON for the C API, model dump | MIT |
| libharu + zlib | instruction PDF | zlib |
| picosha2 | sha256 for fingerprints and the full colour tables of the parity tests (P2.5) | MIT |
| DejaVu Sans font | text in pictures and PDF | Bitstream Vera licence |

Ported algorithms (not linked, re-implemented to give the same numbers; credit them in `THIRD_PARTY_NOTICES.md` and in
the file's header comment): trimesh `subdivide_to_size` / `voxelize_subdivide` / `closest_point` (MIT), scipy.ndimage
label / binary morphology / `distance_transform_edt` / `gaussian_filter` (BSD-3), OpenCV `cvtColor` RGB<->Lab with its
softfloat `cbrt` / `exp` / `log` / `pow` and `kmeans` + its RNG (Apache-2.0), numpy pairwise summation and `RandomState` (BSD-3), CPython `random.Random` (PSF).

### 3.4 Presets (`cpp/CMakePresets.json`)
Configure + build + test presets with the same names. Android and iOS have no test presets: CTest runs on the build
machine, so `cpp/tools/run_android_tests.py` and `cpp/tools/run_ios_simulator_tests.py` run the test programs on the
device or simulator:

| Preset | Platform | Notes |
|---|---|---|
| `windows-msvc` | Windows x64 | Visual Studio generator |
| `linux-gcc`, `linux-clang` | Linux | Ninja |
| `linux-sanitize` | Linux, Clang | ASan + UBSan, `halt_on_error=1` |
| `linux-coverage` | Linux, GCC, Debug | gcov, target `coverage`: gcovr `--fail-under-line 90 --fail-under-branch 75` (same 90 % as Python) |
| `linux-tidy` | Linux, Clang | `CMAKE_CXX_CLANG_TIDY`, every finding is an error |
| `macos` | macOS | universal (arm64;x86_64), Ninja |
| `android-arm64`, `android-x86_64` | Android | NDK toolchain file, `ANDROID_PLATFORM=android-28`, `ANDROID_STL=c++_shared` |
| `ios-device`, `ios-simulator` | iOS | Xcode generator, `CMAKE_SYSTEM_NAME=iOS`, deployment target 16.3, no signing; device: arm64, simulator: arm64 + x86_64 (`CMAKE_OSX_SYSROOT=iphonesimulator`) |

Every preset except `linux-coverage` (Debug: optimised code gives misleading line counts) uses `Release` with
assertions on for tests (`NDEBUG` is removed from the flags of `cpp/tests/` only: the one allowed `CMAKE_CXX_FLAGS_*`
edit, user's yes 2026-12-03, because `/UNDEBUG` makes MSVC warn D9025), plus a `Debug` variant for desktop.

---

## 4. How parity with Python is proven

### 4.1 Three levels of checks
1. **Stage fixtures (bottom-up).** `cpp/tools/parity/make_stage_fixtures.py` runs the **real** Python pipeline on the
   golden cases (`tests/fixtures/public/golden_cases.json`) with recording wrappers patched into the
   `image_to_bricks.pipeline` namespace and into the modules it calls (no change to the Python package). For each
   ported function it writes its inputs and outputs: `cpp/tests/parity_data/<case>/<stage>.json` (scalars, lists,
   options) + `<stage>.<array>.bin` (raw little-endian arrays; shape and dtype in the JSON). A C++ parity test per
   function loads the inputs, runs the C++ function, and compares outputs **exactly**. Keep cases small (12 studs,
   as the goldens) so each file stays under 1 MB (pre-commit `check-added-large-files`).
2. **End-to-end goldens.** The C++ `itb` with `--save-model-json` writes the final model;
   `cpp/tools/parity/compare_builds.py` loads it into the Python `LegoModel` / `PlacedBrick` classes, computes
   `tests/support.fingerprint_model`, and compares with `tests/fixtures/public/<case>.expected_fingerprint.txt`,
   `expected_inventory.csv` and `expected_stock_report.csv`. Same idea for the extra option sets of the Python
   refactor (`run_diff.py`, `run_diff_extra.py` cases in the private notes `private/project_docs/step7-cleanup-handoff.md`): build with Python and with
   C++, compare pieces, CSVs and logs. None of the three golden cases has accents, so their fingerprints do not
   check them; `tests/fixtures/public/model_json_example.json` pins how accents are written and read.
3. **Cross-platform identity.** A C++ test computes a canonical fingerprint (sha256 of the sorted piece list in a
   fixed text format) of the three golden builds and compares it with `cpp/tests/golden/<case>.fingerprint.txt`.
   This test runs on all five platforms, including the Android emulator and the iOS simulator (step P8.2; sha256
   with picosha2).

### 4.2 Equality levels
- **E0, identical:** cells, colour ids, piece lists, CSV text, fingerprints, integer counts, log lines without
  numbers that depend on time. This is the default for everything.
- **E1, identical when printed:** floats that only reach the output through formatted log text (tip angle, centre of
  mass): same text at the printed precision.
- **E2, same content, not same pixels:** PNG pictures and the PDF. Checked by a structural dump (which piece label
  is drawn in which cell of a layer map; page count; `pdftotext -layout` text equal to Python's) plus the user's
  visual review of side-by-side pictures at the gate of P7.

A lower level than E0 for anything except pictures and the PDF is a **deviation**: write it to `DEVIATIONS.md`
(what, why, which tests show it) and get the user's yes.

### 4.2.1 Metrics and tolerances per phase
Every parity test prints its metric and fails when it is outside the tolerance. `cpp/tools/parity/report.py` (P2.1)
collects them into one table per run (`cpp/build/<preset>/parity_report.md`), which goes into the gate message to
the user. CI writes that table into the summary of every job that runs the tests (since Gate P2).

| Phase | What is compared (per golden case and per `run_diff` option set) | Metric | Tolerance (gate) |
|---|---|---|---|
| P2 options | every default of `BuildOptions`; the robot options = defaults + its command line; the options of every golden case read and written back | values differing | 0 |
| P2 stock | parsed rows, keys, counts | rows differing | 0 |
| P2 stock | the loading note Python prints for `stock.csv` | lines differing | 0 |
| P2 numeric | `label` numbering, EDT indices (the distances are unused, not compared); the integer helpers (`//`, `%`, unique, bincount, convolve, morphology, fill) are proven by unit tests, not fixtures (5.1) | elements differing | 0 |
| P2 numeric | `pairwise_sum` (float64) | sums not bit-identical | 0 |
| P2 numeric | `gaussian_filter` (float64; deviation D1 accepted 2026-12-08: weights from `std::exp`) | max abs error (a NaN difference or a differing size counts as infinite; elements not bit-identical: info) | <= 1e-12 (the package does not call it, so no later threshold decision depends on it) |
| P2 random | first 10 000 draws of each replica (numpy `uniform`, CPython `random()` and `choices`) | draws differing | 0 |
| P2 random | `area ** 1.5` for the areas 1 .. 30 (Python: the platform's `pow`) | values not bit-identical | 0 |
| P2 colour | RGB->Lab float of the 2^24 whole colours, uint8 RGB->Lab of the 2^24 colours, Lab->RGB float of the Lab of the 2^24 colours with a, b x 1.3 | tables differing (sha256 of the table) | 0; if a deviation is accepted: max abs error <= 1e-4 (float) / 0 (uint8) and 0 changed palette ids over all colours |
| P2 colour | RGB->Lab float of 1 000 000 seeded half-step colours, Lab->RGB float of 1 000 000 seeded Lab colours | sample sets differing (sha256 of the samples) | 0 |
| P2 colour | RGB->Lab float of 4096 seeded region means, Lab->RGB float of 360 edge colours | elements not bit-identical | 0 |
| P3 mesh | vertices after load / rotate / scale (golden models, the synthetic GLB files of `mesh/`, the cases of `mesh_edits/`) and trimesh's rotation matrices from numpy's sines and cosines (`mesh_rotation/`) | max abs error (mm); a NaN or a differing size counts as infinite; elements not bit-identical (checked where the tolerance is 0, else info) | 0 (bit-identical) for load, scale, rotations by multiples of 90 degrees and the matrices; <= 1e-9 for a rotation by any other angle (deviation D2 accepted 2026-12-20: `std::sin` / `std::cos`; the `trig_` cases) |
| P3 mesh | faces, vertex colours, texture coordinates, base colour factor and texture after load | values differing | 0 |
| P3 voxels | trimesh's matrix after voxelise and fill (golden models, the cases of `voxels/`); the matrix and origin after `downsample_voxels`, the grid, origin and pitch of `voxelize_mesh`, the cells after `voxels_to_lego_units`, `surface_mask` and `_reconnect` (golden models, the cases of `voxel_grids/`); the cells after `thicken_thin`, `widen_joints`, `thicken_sheets`, `add_prop` (and its post), `drop_cells_in_boxes` (and the removed cells per box) and `ground_overhangs` (and its fills) (the cases of `shape_edits/`, `ground_overhangs` also on the golden robot); the same grids of the golden models chained in C++ from the GLB file (since Gate P3) | cells differing (another shape counts as infinite); origin, pitch and lists of cells: values not bit-identical (another number of values counts as infinite); after `subdivide_to_size`: vertex and triangle counts and the triangle corners in canonical order, values not bit-identical; the refused cases: cases not refused | 0 |
| P4 colours | closest points on triangles, barycentric weights (float64; the cases of `colour_sampling/`) | values not bit-identical | 0 |
| P4 colours | candidate triangles of the k-d tree (deviation D3 accepted 2026-12-24: equal squared distances in proxy order) | lists differing | 0 |
| P4 colours | face sample points (float64), colours of `colour_at` at given points (uint8; the cases of `surface_colours/`) | values not bit-identical, colours differing | 0 |
| P4 colours | sampled RGB per surface cell (uint8), k-means labels, palette ids after every clean-up rule | cells differing | 0 |
| P4 colours | cells and colours after `open_gaps`, `fill_pinholes`, `join_corners` and `fix_gaps_and_pinholes` (the cases of `gap_fixes/`, the stage of every golden build); the removed spurs and the added cells | cells differing, values not bit-identical | 0 |
| P4 colours | colours after `apply_front_ovals`, `paint_front_ovals`, `apply_paints`, `_finish_colours`, cells and colours after `carve_cape_gap`, the bands of `band_index`, the back side and share of `_back_direction` (the cases of `hand_edits/`, the stage `_finish_colours` of every golden build) | cells differing, values not bit-identical | 0 |
| P4 colours | OpenCV k-means labels and compactness (the cases of `palette_matching/`) | labels differing, values not bit-identical | 0 |
| P4 colours | CIEDE2000 distances (float32; deviation D4 accepted 2026-12-24) | max error / max(1, distance) | 1e-5 |
| P4 colours | nearest palette ids, enhanced RGB (uint8), palette ids of `cluster_to_lego` and `map_regions_to_lego` | ids differing, cells differing | 0 |
| P4 colours | sampled RGB, palette ids of `cluster_to_lego` and `assign_voxel_colors`, grid and colours after `fix_gaps_and_pinholes` of the golden models chained in C++ from the GLB file (since Gate P4) | cells differing | 0 |
| P5 packing | piece list after each pass (x, y, z, w, d, h_plates, colour, kind) | pieces differing (symmetric difference) | 0 |
| P6 base | stand pieces, stand layers of the grid, base fill pieces and ledger, layout placement, plates and untied-seam lines, the automatic base margin (P6.4) | pieces differing, cells differing, entries differing, studs differing | 0 |
| P6 model | the model file of `build_model` built in C++ from the GLB file (byte for byte the committed `build_model.model.json`, whose fingerprint, inventory CSV and stock report CSV `compare_builds.py` checks), the stock after the build | lines differing, entries differing | 0 (since Gate P6) |
| P6 stability | support hull edges (qhull's order and equations), centre of mass, nearest edge, its direction and the verdict, contacts, weak joints and the report rows, tip angle and extra margin | values not bit-identical, entries differing; tip angle and extra margin: relative error | 0 / <= 1e-9 (the printed text comes with P8) |
| P6 build order | sub-assemblies of the build plan (names, join layers, colour indexes, blocked and compact flags, joining pieces, pieces, step layers, floating pieces), pieces built from owned pieces, owned and to-buy counts and kinds per layer, layers complete from the bottom | values differing | 0 |
| P7 CSV | inventory, stock report, buy list | bytes differing (after LF normalising) | 0 |
| P7 pictures | layer map content dump (label + colour per cell, marks, arrow) | entries differing | 0 |
| P7 pictures | pixels vs Python's PNG | SSIM (info only, rendering differs) | report; user's visual yes at the gate |
| P7 PDF | page count, page order, images per page, `pdftotext` words (whitespace normalised) | differences | 0 |
| P8 logs | log lines without timings and listed exceptions | lines differing | 0 |
| P8 speed | median of 5 runs, C++ vs Python, per case | speed-up | info; target >= 5x on bear (report, not a gate) |
| P8 memory | peak resident memory per case | MB | info; mobile budget <= 500 MB for a 16-stud build |
| P8/P9 platforms | canonical fingerprint on Windows, Linux, macOS, Android, iOS | platforms differing | 0 |

**When a deviation is accepted** (only with the user's yes, recorded in `DEVIATIONS.md`), the build-level fallback
tolerances are: piece count difference <= 1 % per case, filled-cell IoU >= 0.99, same palette colour on >= 99 % of
visible cells, and every invariant still holds (exact cover, no loose pieces, one connected assembly, tip angle >=
`--min-tip-angle`, stock ledger = recount of the final pieces). C++ then gets its own frozen goldens for that case,
and the Python ones stay the reference for every other case.

### 4.3 Known traps (read before porting the module)
- **numpy `round` is round-half-to-even** (trimesh voxel indices use it): use `std::nearbyint` with the default
  rounding mode, never `std::round`.
- **numpy `sum` uses pairwise summation** (blocks of 8, 128-element threshold). Where a float sum decides something
  (comparison, threshold, argmax), port numpy's pairwise algorithm (`itb::numeric::pairwise_sum`). The pinned numpy
  2.2 also runs the reduction in chunks of 8192 values (its buffer size), each chunk summed pairwise and added in
  order; numpy 2.5 does not (found in P2.3a: the cloud's 2.5.3 and the PC's 2.2.6 gave different sums above 8192
  values). The numpy upgrade (`STATUS.md`, "update all dependencies") must re-record and adapt `pairwise_sum`.
- **Python sorts are stable.** Use `std::stable_sort` with the same key for every `sort` / `sorted` / `kind="stable"`.
  `np.unique` returns sorted values. `np.argsort` without `kind=` is not stable: check each use; if ties are
  possible, find what numpy does for that size and dtype, or stop and ask.
- **Dict order is insertion order** in Python. Never let `unordered_map` iteration order reach the output; use a
  vector, a `std::map` with the same key order, or an insertion-ordered map.
- **Integer division and modulo** of negatives differ (`//`, `%` floor in Python, truncate in C++): use helpers
  `floor_div`, `floor_mod`.
- **`ndimage.label`** numbers regions in raster order (z, then y, then x) with the given structure; port that order.
- **`distance_transform_edt(..., return_indices=True)`**: the chosen nearest index on ties depends on scipy's
  algorithm; port scipy's separable algorithm exactly, then test on random masks against fixtures.
- **OpenCV `cvtColor`**: the float RGB->Lab path (`rgb_to_lab`, inputs are `uint8 / 255`) and the uint8 path
  (`surface_cleanup`, fixed-point lookup tables) are different code. Port both from the OpenCV version in
  `requirements.txt`. Both input sets are finite (2^24 colours): the fixture holds the sha256 of the full output
  table, so the C++ test checks all 16.7 million colours exactly. Lab->RGB float: the sha256 of the boosted Lab of all 2^24 colours plus seeded samples and an edge grid (P2.5b).
  Found in P2.5 (OpenCV 5.1.0 source): the package passes images one pixel wide (`reshape(-1, 1, 3)`), so OpenCV
  runs its scalar loop for every pixel; its SIMD loop (8 pixels in a row) gives other bits for Lab->RGB (138 068 of
  200 000 pixels, up to 7.9e-6). Port the scalar loops, and keep the one-pixel shape in Python. OpenCV builds all Lab
  tables with its own softfloat (IEEE + - * /, fused `mulAdd`, its own `cbrt`, and `pow` from its own `exp` / `log`),
  so they do not depend on the platform; IPP is off for Lab, the ARM HALs have no Lab, and `color_lab.cpp` is built
  for the baseline only (SSE3 on x86-64, no FMA). Float RGB->Lab with sRGB is fixed point (int16 table 33^3,
  trilinear weights in 1/16). The medians of `cluster_to_lego` reach `rgb_to_lab` in steps of 0.5 (511^3 inputs);
  region means (`--color-groups 0`) are any float32. Around the calls: `enhance_colors`' float32 `** 0.85` uses the
  platform's `powf` (numpy with SVML on Linux misses the correctly rounded value for 3184 of the 16 331 L values that
  occur; `double` pow rounded to float misses none). Decided in P4.2 (user, 2026-12-24): Windows numpy was correctly
  rounded for all of them, and `enhance_colors` now raises in float64 and rounds to float32 (`_float32_power`).
- **OpenCV `kmeans` with `KMEANS_PP_CENTERS` after `cv2.setRNGSeed(0)`**: port OpenCV's `kmeans` and its `RNG`
  (multiply-with-carry, `state = (uint64)(unsigned)state * 4164903690U + (unsigned)(state >> 32)`), with the same
  float32 arithmetic and loop order. Time box: 1 day; then stop and ask.
- **`np.random.RandomState(seed).uniform`** (base waves, `stand.py`): MT19937 with numpy's legacy seeding
  (`init_genrand(seed)`) and 53-bit doubles from two draws (`(a >> 5) * 67108864 + (b >> 6)) / 9007199254740992`.
  numpy's seeding of an integer is exactly the constructor `std::mt19937(seed)` (P2.4, `LegacyRandomState`). numpy
  accepts seeds 0 .. 2^32 - 1 only; `--base-seed` has no range check in Python, and C++ `BaseOptions::zone_seed` is an
  `int` (see P6 / P8.1).
- **`random.Random(seed).choices(..., weights=...)`** (`joint_retile.py`): CPython seeds MT19937 with
  `init_by_array` of the seed's 32-bit words; `random()` is the same 53-bit formula; `choices` uses
  `bisect(cumulative_weights, random() * total)`. Port exactly; test the first 10 000 draws against a fixture.
  Done in P2.4 (`PythonRandom`: `init_by_array` handed to `std::mt19937` through a seed sequence). The weights
  `area ** 1.5` go through the platform's `pow`, which is not always correctly rounded (glibc misses from area 1335
  on); C++ uses `power_three_halves` (`sqrt(area^3)`, correctly rounded), equal to Python for the areas 1 .. 30 the
  re-tiling weighs; `test_cpp_random_fixtures.py` checks that on every platform of the Python CI. The P5 port must
  call `choices` for every uncovered cell of a random draw (one `random()` each, also with a single option).
- **GLB loading (P3.1a, done):** `itb::mesh::load_mesh` reads the node tree of the JSON itself (nlohmann) because cgltf
  keeps node transforms in float32 and trimesh uses float64; cgltf serves the accessors, buffers and image bytes. It
  copies trimesh 5.2.2: the first mesh reached from the scene, matrix or translation / rotation / scale, identity
  thresholds of 1e-8, winding reversed for a mirror, float32 UV with V = 1 - v, vertex colours only without a material.
  numpy's BLAS adds the products of a matrix product fused, so `multiply` and `transform_point` use `std::fma`; without
  it one test case was 1 ulp off. If a case is not bit-identical on another numpy / CPU, list a deviation first.
  Rejected: more than one mesh part or triangle list, JPEG / 16-bit / WebP textures, specular-glossiness materials.
  cgltf 1.15 has published CVEs: never call `cgltf_validate()` or `cgltf_accessor_unpack_floats()`, and check every
  accessor before reading it (`glb_loading.cpp`). stb_image is pinned to one commit (no release tags): the one
  exception to "submodules pinned to release tags" (3.1, 3.3), decided with the user 2026-12-20.
- **trimesh `voxelized(pitch).fill()`**: `subdivide_to_size` until every edge <= pitch / 2, vertices -> `round(v /
  pitch)`, unique, then `fill` = `binary_fill_holes`. Port the float operations in the same order.
- **Log lines with numpy arrays** (`Voxel origin ... [0. 1. 2.]`): reproduce numpy's print format for these few
  lines, or list them in `cpp/tools/parity/log_line_exceptions.txt` with a reason (needs the user's yes).

### 4.4 Floating point
- Never `-ffast-math`, `-Ofast` or `/fp:fast`. GCC/Clang: `-ffp-contract=off` (Clang on arm64 contracts to FMA by
  default, which changes results on Apple and Android). MSVC: `/fp:precise`, no `/fp:contract`.
- Use `double` where Python uses float64 and `float` where numpy / OpenCV use float32, in the same order of
  operations. Name constants without changing the order of operations.

### 4.5 Random numbers
All replicas live in `src/numeric/random/` with tests against Python fixtures. No `std::rand`, no
`std::uniform_*_distribution` (their results differ between standard libraries). `std::mt19937` is used: the standard
fixes its output, so it is the MT19937 of numpy and CPython bit for bit (P2.4).

---

## 5. Clean code in C++ (the project rules, made concrete)

### 5.1 Rules
`docs/CLEAN_CODE_SKILL.md` applies unchanged. In C++ that means:
- **Names** say what they are without reading the body. Same names as the Python function when it is a port
  (`count_single_stud_joints`, `find_weak_joints`), so the mapping stays obvious. Types `PascalCase`, functions and
  variables `snake_case`, constants `UPPER_SNAKE` (`constexpr`, in `consts.hpp` or the top of the file), members of
  classes with invariants `snake_case_` (trailing underscore). Namespaces mirror the Python packages:
  `itb::mesh`, `itb::colours`, `itb::packing`, ...
- **Functions** do one thing: <= 30 lines of body, <= 5 parameters (group the rest in a struct, as Python groups them
  in dataclasses), nesting <= 3, cognitive complexity <= 15. **Files** <= 600 lines.
- **Types instead of tuples:** a struct with named fields wherever Python has a dataclass or NamedTuple.
  `Grid3D<T>` is indexed `[z, y, x]` and says so in its Doxygen comment. Units in names (`width_studs`,
  `height_plates`, `angle_degrees`).
- **No magic numbers.** Every tuning value is a named `constexpr` with a comment on unit and meaning, and the same
  default as the Python option (one place: `options.hpp`, checked against the Python defaults by a parity test).
- **No global mutable state.** Options come in as `const BuildOptions&`. No non-const `static` variables.
- **Ownership:** RAII only. No `new` / `delete`, no owning raw pointers, no C arrays. `std::span` and
  `std::string_view` for views. `const` by default, `[[nodiscard]]` on every function that returns a value.
- **Errors:** fail early at the edge (CLI, C API) with a clear message: option name, the value, the allowed range.
  Exceptions derived from `itb::Error`; `catch (...)` only at the two boundaries (`main`, the C API) where it is turned
  into a message. A fallback prints a `WARNING` line.
- **Logging:** one logger (console + `run_log.txt`), the **same greppable lines as Python** (`VERDICT`, `Accent:`,
  `L pieces:`, ...), checked by `compare_logs.py`.
- **Docs:** Doxygen `///` comment on every public declaration: purpose, parameters, return value, units / coordinate
  system, side effects. Doxygen runs with `WARN_AS_ERROR = FAIL_ON_WARNINGS`.
- **Tests:** every function gets a unit test (synthetic data) and, when it is a port, a parity test. Test names say
  the behaviour: `TEST(LayerPacker, HiddenCellsTakeAnyOwnedColour)`. One concept per test, no order dependence.
- **Standard library first** (user's rule 2026-12-06): use what `std` offers (`std::ranges` algorithms, `<numeric>`,
  containers, `std::span`) before writing anything of our own; no reinvented wheels. Own code only where `std` has no
  equivalent (Python's `//` / `%`, `np.bincount`, neighbour counts) or where a float result or an order depends on
  numpy's / scipy's algorithm (`np.sum`'s pairwise order, the region numbers of `label`, the tie choice of the EDT
  indices, `gaussian_filter`): only those copy the library's algorithm step by step. A new third-party library still
  needs the user's yes (2.4).
- **No dead code**, no commented-out code, no `// step 17` history in code.
- Include guards in every header, not `#pragma once` (user's choice 2026-12-03: standard C++), named after the path:
  `itb/core/consts.hpp` -> `ITB_CORE_CONSTS_HPP`. No `using namespace` in headers, includes sorted by clang-format, `misc-include-cleaner` clean.

### 5.2 Warnings are errors (`cmake/ItbCompilerWarnings.cmake`)
Applied to every own target with `itb_set_warnings(target)`; third-party targets are `SYSTEM` and get no flags.
- MSVC: `/W4 /WX /permissive- /external:W0 /external:anglebrackets /w14242 /w14254 /w14263 /w14265 /w14287
  /we4289 /w14296 /w14311 /w14545 /w14546 /w14547 /w14549 /w14555 /w14619 /w14640 /w14826 /w14905 /w14906 /w14928`
  and `/WX` for the linker.
- GCC and Clang: `-Werror -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wnon-virtual-dtor
  -Wold-style-cast -Wcast-align -Wunused -Woverloaded-virtual -Wnull-dereference -Wdouble-promotion -Wformat=2
  -Wimplicit-fallthrough -Wmisleading-indentation`; GCC adds `-Wduplicated-cond -Wduplicated-branches
  -Wlogical-op -Wuseless-cast`.
- Linker: `-Wl,--fatal-warnings` where the linker supports it (not Apple ld).
- CMake: configure with `--warn-uninitialized -Werror=dev`.

### 5.3 clang-tidy (`cpp/.clang-tidy`)
`Checks: bugprone-*, cert-*, clang-analyzer-*, concurrency-*, cppcoreguidelines-*, misc-*, modernize-*,
performance-*, portability-*, readability-*` and `WarningsAsErrors: '*'`, `HeaderFilterRegex` for
`cpp/(include|src|apps)` only. Settings: `readability-function-size` (LineThreshold 30, ParameterThreshold 5,
NestingThreshold 3), `readability-function-cognitive-complexity` Threshold 15, `readability-identifier-naming` as in
5.1, `readability-identifier-length` with ignored names `x|y|z|w|d|i|j`, `cppcoreguidelines-avoid-magic-numbers`.

### 5.4 Formatting
clang-format (Google base, column limit 120 like ruff, 4-space indent), gersemi for CMake files. Both run in
pre-commit and in CI with "check only".

### 5.5 `cpp/tools/check_source_rules.py` (runs in pre-commit and CI)
Fails on: a source file over 600 lines; `NOLINT` without a check name and a reason (`// NOLINT(check): reason`);
`std::rand`, `std::*_distribution`, `unordered_map` / `unordered_set` in files under `src/` that write output
(allow-list per file with reason), `-ffast-math` anywhere.

### 5.6 Allowed exceptions (complete list; adding one needs the user's yes)
- `modernize-use-trailing-return-type`: off (style only).
- `cppcoreguidelines-pro-bounds-pointer-arithmetic` and `-pro-type-reinterpret-cast`: allowed only in
  `src/numeric/` binary I/O and the C API, each with `NOLINT(check): reason`.
- Tests: `cppcoreguidelines-avoid-magic-numbers` and `readability-magic-numbers` off under `cpp/tests/`
  (as `PLR2004` in Python tests).
- CMake >= 4.5: `CMD_NON_TARGET_DIRECTIVE` ignored while the googletest submodule is added
  (`ItbThirdParty.cmake`): its own CMake files use `include_directories()`.
- pre-commit `trailing-whitespace` and `end-of-file-fixer`: off for `cpp/tests/parity_data/*.bin` (raw arrays,
  compared byte for byte; the JSON files stay checked).
- `// NOLINTNEXTLINE(readability-identifier-naming)` on `result_type` of the seed sequence in
  `src/numeric/random/python_random.cpp`: the C++ standard's seed-sequence requirements demand that exact name (user's
  yes 2026-12-08, P2.4).
- gcovr `--exclude-throw-branches` in the `coverage` target: the compiler's exception edges of every call that can
  throw (nlohmann/json, `std::format`, containers) are not branches of our code and tests reach few of them (cloud
  count of P1.3: 65.5 % with, 79.6 % without them). The thresholds stay 90 % lines and 75 % branches (user's yes
  2026-12-06).

---

## 6. Phases and steps

Each step is one commit. Estimates are agent working days with the user reviewing. Part A (P0-P10): about
**4–6 weeks**. Part B (MODEL_PLAN.md): about 3–4 months for M0-M8, alongside Part A.
**Gate** = all of its points must hold before the next phase starts.

### P0 Scaffolding and the five-platform pipeline (4–5 days, 7 small PRs)
Each step below is one PR. Platforms join CI one at a time, so every PR is green before the next one starts.
- **P0.1 skeleton + desktop build** `cpp/` folders of 3.1 (only what is used now), top-level `CMakeLists.txt`,
  `CMakePresets.json` with the desktop presets (`windows-msvc`, `linux-gcc`, `linux-clang`, `macos`),
  `cmake/ItbCompilerWarnings.cmake`, `ItbFloatingPoint.cmake`, `ItbThirdParty.cmake`, `ItbModule.cmake`. Submodule
  googletest. A tiny module `core/consts` (the palette of `consts.py`) with a unit test. Built and tested locally on
  Linux (cloud) and Windows (user).
- **P0.2 format + lint config** `.clang-format`, `.clang-tidy`, `.clangd`, the `linux-tidy` preset; clang-format,
  clang-tidy and gersemi pinned in `requirements-dev.in` (pip-compile); `cpp/tools/check_source_rules.py` + its tests
  (strict Python rules). Pre-commit hook entries written to `notes/cpp_port/.pre-commit-config.yaml` for the user to
  merge.
- **P0.3 desktop CI** (files in `notes/cpp_port/.github/workflows/`, the user copies them): `cpp_ci.yml` (runs on
  push / PR when `cpp/**`, `docs/cpp_port/**` or the C++ tool pins change; `concurrency` like `ci.yml`) calling the
  reusable `cpp_desktop.yml` (windows-msvc, linux-gcc, linux-clang, macos on `macos-latest` and `macos-15-intel`).
  Dependabot: `gitsubmodule` ecosystem.
- **P0.4 quality CI** `cpp_quality.yml`: `linux-tidy`, `linux-sanitize`, `linux-coverage` (gcovr thresholds of 3.4),
  format check, Doxygen with warnings as errors, `check_source_rules`. Presets and `ItbSanitizers` / `ItbCoverage`
  cmake files in the same PR (`ItbStaticAnalysis` and `linux-tidy` came with P0.2). `cpp_ci.yml` gets the job
  `cpp-passed` (`if: always()`, fails unless every workflow in its `needs` succeeded) and runs on every pull request;
  it is the C++ check that branch protection requires (user adds it after the merge).
  Every later platform workflow (P0.5, P0.6, `cpp_parity.yml`) is added to the `needs` of `cpp-passed`.
- **P0.5 Android** presets `android-arm64` / `android-x86_64`, `cpp_android.yml`: NDK setup, both ABIs, emulator
  runner (KVM), `adb push` the GoogleTest binaries + test data, run them with `adb shell`. Dependabot: `gradle` comes
  later with the Gradle project (P9.2).
- **P0.6 iOS** presets `ios-device` / `ios-simulator`, `cpp_ios.yml` (`macos-26-intel`): build both, boot a simulator,
  run the test binaries with `xcrun simctl spawn` (`cpp/tools/run_ios_simulator_tests.py`).
- **P0.7 thin slice** submodule cgltf; `itb` CLI that loads a GLB and prints the triangle count and bounding box; test
  on `tests/fixtures/public/robot.glb` (data path through a compile definition), on all five platforms.
- **Checks bite (no PR):** on a throw-away local commit add an unused variable, a narrowing conversion and a function
  with 6 parameters; confirm the build and tidy fail; keep the output for the reel (R2); drop the commit.
- **Gate P0:** all CI jobs green on `main`; the planted warning failed; `ARCHITECTURE.md` lists the pinned versions.
  **Reel R1.**

### P1 Parity harness (2 days)
- **P1.1** `cpp/tools/parity/make_stage_fixtures.py`: recording wrappers, fixture writer, `--check` mode that fails
  when committed fixtures are stale (runs in a new CI job `cpp_parity.yml` on Linux with the pinned Python venv).
- **P1.2** C++ fixture reader (`tests/parity/fixture.hpp`: JSON + `.bin` arrays -> `Grid3D<T>`, vectors, options).
- **P1.3** `PlacedBrick` / `LegoModel` in C++, the model file (JSON text), and `compare_builds.py` (JSON -> Python
  model -> `fingerprint_model`). Test: a model JSON written by a Python helper round-trips to the same fingerprint.
  The option `--save-model-json` of `itb` comes with P8.1: nothing in `itb` builds a model before P6.
- **P1.4** (Gate P1 follow-up) `make_stage_fixtures.py` also writes `parity_data/<case>/build_model.model.json`
  (the final model in the model file format, written by `cpp/tools/parity/model_json.py`), and a C++ parity test
  writes the final model of every golden case with `model_to_json_text` and compares the text with that file byte
  for byte. This keeps the claim of Gate P1 checked in CI on all five platforms until P8.2 compares real builds.
- **Gate P1:** the robot fixture loads in C++, and its final piece list, written back as JSON, gives the Python golden
  fingerprint.

### P2 Core and numeric replicas (3–4 days)
- **P2.1** `options` (every option group of `options.py`, same defaults), parity test against the Python defaults
  dumped to JSON. Also `cpp/tools/parity/report.py` (4.2.1): the metric table of a run, for the gate messages.
  Done as one step: `options.hpp` has no `.cpp` (nothing to compile yet); the metric line and `report.py` are in
  ARCHITECTURE.md, "Parity metrics".
- **P2.2** `stock` (CSV loading rules: ignore unknown rows, same keys) + parity on `tests/fixtures/public/stock.csv`.
  Done as the loading half of `Stock.from_csv` only (see ARCHITECTURE.md, "Stock"): the used-piece ledger and the report are
  ported by the steps that first use them.
- **P2.3** `numeric`: `label`, binary dilation / erosion (structure, iterations, border value), `binary_fill_holes`,
  `convolve`, `gaussian_filter`, `distance_transform_edt` with indices, `unique` / counts, `pairwise_sum`,
  `floor_div` / `floor_mod`. Parity tests on seeded random arrays generated by the fixture tool.
  Split in four PRs (user's yes 2026-12-06): **P2.3a** `floor_div` / `floor_mod`, `pairwise_sum`, `unique` / counts +
  `bincount`, `convolve`, and the seeded fixture of the sum (`numeric_fixtures.py`); **P2.3b** `label`, dilation / erosion,
  `binary_fill_holes`; **P2.3c** `distance_transform_edt` with indices; **P2.3d** `gaussian_filter` (float64; the brick
  step does not call it today, implemented anyway: user's decision 2026-12-06). Only the calls and parameters the
  package uses are covered (ARCHITECTURE.md, "Numeric replicas"). Integer results (`//` / `%`, unique, bincount,
  convolve of counts, dilation / erosion, fill) are identical with any correct implementation: plain code on top of
  `std` (5.1), proven by unit tests (user's decision 2026-12-06: no parity fixtures for them). Exact copies of the library's algorithm only where floats or an order decide:
  `pairwise_sum` (needed by `stability._centre_of_cells_mm`: z = (i + 0.5) * 3.2 is not exact in binary, so the order
  of the additions changes the last bits of the centre that the tip angle is computed from), `label` numbering, the EDT
  indices and `gaussian_filter`.
- **P2.4** Random replicas (4.5) with first-10 000-draws parity tests. Done: `LegacyRandomState`, `PythonRandom`,
  `random_double_53bit` and `power_three_halves` (ARCHITECTURE.md, "Numeric replicas").
- **P2.5** Colour conversions (OpenCV float and uint8 Lab paths), full-table sha256 tests. Split (user, 2026-12-12):
  **P2.5a** soft maths, the RGB->Lab table and float RGB->Lab. Done: `OpenCvLabConverter::rgb_to_lab`,
  `opencv_cube_root`, `opencv_power` (ARCHITECTURE.md, "Numeric replicas"). **P2.5b** float Lab->RGB and uint8
  RGB->Lab. Done: `OpenCvLabConverter::lab_to_rgb`, `OpenCvByteLabConverter` (ARCHITECTURE.md, "Numeric replicas").
- **Gate P2:** every replica E0 against its fixtures on all five platforms (CI); `gaussian_filter` within 1e-12 (deviation
  D1, `DEVIATIONS.md`). **Reel R3** (first identical hash). Passed 2026-12-19 (STATUS.md, "Gate P2 review").

### P3 Mesh (3 days)
- **P3.1a** (done) GLB loading with node transforms, vertex colours, UV + base colour texture (stb_image).
- **P3.1b** (done) rotate (about the centroid, as `rotate_mesh`), scale to target studs with the Z stretch.
- **P3.2a** (done) Voxelise the surface: trimesh `subdivide_to_size` + `voxelize_subdivide` + fill.
- **P3.2b** (done) Supersampling + `downsample_voxels` (thin rule, box, reconnect),
  `voxelize_mesh`; `voxels_to_lego_units` (hollow, shell); `surface_mask`.
- **P3.3** (done) `shape_edits` (`thicken_thin`, `widen_joints`, `thicken_sheets`,
  `add_prop`), `drop_cells`, `ground_overhangs`. `fix_gaps_and_pinholes` of `shape_edits` moved to P4.3 (user,
  2026-12-21): it calls the clean-up rules of P4.3 and `fill_from_nearest` of P4.1.
- **Gate P3:** the voxel grids of all three golden cases E0. Passed 2026-12-23 (STATUS.md, "Gate P3 review").

### P4 Colours (4–5 days)
- **P4.1** `colour_sampling`, in two PRs (user, 2026-12-24):
  - **P4.1a** (done) closest point on triangles, barycentric weights, the candidate triangles of the nanoflann k-d tree
    (deviation D3: equal distances in proxy order).
  - **P4.1b** (done) face sample points, texture and vertex-colour lookup, the best distance per cell, `--missing-rgb`, interior
    fill with `distance_transform_edt` indices (`fill_from_nearest`); golden sampled RGB E0.
- **P4.2** `palette_matching` incl. the k-means replica (time box 1 day for exact k-means; then stop and ask).
- **P4.3** `surface_cleanup` and the single rules, in three PRs (user, 2026-12-24):
  - **P4.3a** (done) `gap_spurs`, `pinholes`, `corner_joins` and `fix_gaps_and_pinholes` of `mesh/shape_edits.py`
    (from P3.3), which runs `open_gaps`, `fill_pinholes`, `join_corners`, `ground_overhangs` and `drop_cells_in_boxes`
    (both done in P3.3) and colours the new cells (`fill_from_nearest`; the fills of `ground_overhangs` name the column
    whose colour they take).
  - **P4.3b** (done) `color_cleanup`, `trim_snap` and `surface_cleanup` (without `denoise_voxel_colors` and
    `unify_layer_regions`, which module constants keep off in the pipeline).
  - **P4.3c** (done) `fur_ovals`, `hand_edits`, `cape_carve` and `_finish_colours`; first the Python fix of
    `fur_ovals.band_index` (float64 `np.hypot` used the platform's libm; now exact integers, the same bands).
- **Gate P4** (passed 2026-12-25, STATUS.md "Gate P4 review"): colour grids of all three golden cases E0.

### P5 Packing (6–8 days, the largest phase)
Port in dependency order, each with parity tests: `layer_packer`, `assembly`, `retile_setting`, `placement`,
`joint_retile`, `tie_repair`, `anchor_floating`, `merge_plates`, `cleanup`, `l_pieces`, `accents`, `accent_merge`.
P5.1 is `layer_packer`. The rest is grouped into four steps (user's choice, 2026-12-25), in order: P5.2 `assembly`,
`retile_setting`, `placement`; P5.3 `joint_retile`, `tie_repair` (650 lines in Python: split into files <= 600 lines);
P5.4 `anchor_floating`, `merge_plates`, `cleanup`; P5.5 `l_pieces`, `accents`, `accent_merge`.
P5.1 `layer_packer` done (2026-12-25, STATUS.md "P5.1 layer packer"). P5.2 done (2026-12-25, STATUS.md "P5.2
assembly, retile_setting and placement"): `placement` there is the figure packing only; the stand waits for P6.
P5.3 done (2026-12-25, STATUS.md "P5.3 joint_retile and tie_repair"): `repair` without the 1x1 clean-up
(`cleanup_small`, P5.4); the C++ copies CPython's set order where tie_repair.py walks a set. P5.4 done (2026-12-25,
STATUS.md "P5.4 anchor_floating, merge_plates and cleanup"): with it `repair` runs `cleanup_small`. P5.5 done
(2026-12-26, STATUS.md "P5.5 l_pieces, accents and accent_merge"): every module of P5 is ported.
- **Gate P5:** piece lists after packing and repair E0 for the three golden cases and the `run_diff` option sets.
  Passed (2026-12-26, STATUS.md "Gate P5 review"): `PackingChainFixture` chains the whole packing in C++.

### P6 Base and analysis (4 days)
Split (user, 2026-12-26): P6.1-P6.3 one PR (`stand`, `base_pieces`, `base_packer`, `base_layout`, `base_ties`, `base_fill`; done), P6.4 `stability` (Opus; done), P6.5 `build_order` + `owned_layers` (done), then Gate P6 (done).
`stand` (incl. the RandomState waves, `LegacyRandomState` of P2.4), `base_pieces`, `base_packer`, `base_layout` (`--base-layout` file),
`base_ties`, `base_fill`, `stability` (2-D convex hull of our own; same numbers as scipy `ConvexHull` area and
inclusion tests), `build_order`, `owned_layers`.
- **Gate P6:** full model E0: `compare_builds.py` passes for robot, frog, bear (fingerprint, inventory, stock report).
  **Reel R4** (Python vs C++ time on the same bear build, real `time` output).
  Passed (2026-12-26, STATUS.md "Gate P6 review"): `itb::pipeline::build_model` writes the golden model files byte
  for byte. Reel R4 is done after the gate; how is decided with the user (user, 2026-12-26).

### P7 Outputs (5–6 days)
- **P7.1** CSV writers (inventory, stock report, buy list): byte-identical text (E0). Done; the owned-layers CSV too.
- **P7.2** `raster`: RGB image type, lines / polygons / filled rectangles, text with stb_truetype and the shipped font,
  PNG out with stb_image_write. Done (ARCHITECTURE.md "Raster (P7.2)").
- **P7.3** `fast_render` (iso views), `elevation` (flat views), `build_maps` / layer maps (labels, hanging marks,
  front arrow, stud grid), `view_sides`. Done (ARCHITECTURE.md "Views and maps (P7.3)").
- **P7.4** step pictures (user, 2026-12-29: the PDF split off): the `fast_render` callers that need the whole
  pipeline, i.e. the layer maps, the sub-assembly maps and views, the four isometric views with their overview and the
  step views, with Python's file names (`generate_build_layers`, `generate_subassembly_images`,
  `generate_isometric_view_set`, `generate_cumulative_layer_renders`). Done (ARCHITECTURE.md "Step pictures (P7.4)").
- **P7.5** PDF with libharu: cover, parts tables per layer, layer pages, sub-assembly pages, add-later notes,
  Own / Buy. Structural dump + `pdftotext` comparison (E2).
  The cover also credits DejaVu Sans (Bitstream Vera licence, text in `assets/fonts/DejaVuSans.LICENSE.txt`), because
  the pictures in the PDF are drawn with it; Python draws with the same file and prints the same credit (user,
  2026-12-30). Done (ARCHITECTURE.md "Instruction PDF (P7.5)").
- The `--debug` images (planned as P7.5 "only if time allows") are dropped (user, 2026-12-29), see "Out of scope".
- **Gate P7:** CSVs E0; pictures and PDF E2; the user reviews side-by-side pictures (Python left, C++ right) for the
  bear case and says yes. **Reel R5** (first LEGO PDF made by C++).
  How: `python cpp/tools/parity/side_by_side.py bear --outdir <new folder>` builds the case with both sides and writes
  the review pictures and `index.html` (ARCHITECTURE.md "Gate P7 review").

### P8 Command line and full parity (2–3 days)
- **P8.1** `itb` with every option of `model_to_bricks.py` (same names, defaults, validation messages; CLI11 cannot
  reproduce argparse's exact usage text: the option name and the reason must match). The log lines of the shape edits
  (`shape_edits.py`, `pipeline.py`) and `drop_cells.format_box` come here too (P3.3).
  `--base-seed`: today Python accepts any int and numpy fails only for a seed outside 0 .. 2^32 - 1 when zones are
  drawn, while C++ `BaseOptions::zone_seed` is an `int`. Plan (user, 2026-12-08): limit `--base-seed` in Python to
  0 .. 2^31 - 1 with a clear message (a small Python change with its test, before or with P6 / P8.1), and give the C++
  option the same check.
- **P8.2** `compare_builds.py` over all golden cases and the `run_diff` / `run_diff_extra` / `run_diff_pdf` option
  sets: pieces, CSVs, logs. CI job `cpp_parity.yml` runs it on every push. Also the cross-platform canonical
  fingerprint test (4.1, level 3) with picosha2 and `cpp/tests/golden/<case>.fingerprint.txt`.
  From Gate P2: `report.py` gets the list of metrics a run must print (a test that is filtered out or stops before its
  metric line now still gives "all ok"), and the stock loading note, which `stock_fixture_test.cpp` holds as text copied
  from Python's output, comes from the recorded log lines (the P8 log comparison) instead.
- **P8.3** Benchmarks: `cpp/tools/parity/benchmark.py` times Python and C++ on the three cases (5 runs, median).
- **Gate P8:** every case E0 (pictures / PDF E2), logs equal except the listed exceptions. Cross-platform fingerprint
  test green on all five platforms. **Reel R7** (same bear, five platforms, identical pieces).

### P9 Android and iOS (5–6 days)
- **P9.1** C API (`itb_capi.h`): `itb_build(const char* glb_path, const char* options_json, const char* outdir)` ->
  result JSON (piece count, layer count, files written, warnings) and `itb_last_error()`. Options JSON uses the CLI
  option names, parsed by the same code as the CLI (no second option list). Unit tests on desktop.
- **P9.2** Android: `cpp/platforms/android` Gradle project: library module (CMake through `externalNativeBuild`,
  JNI wrapper, Kotlin API `ImageToBricks.build(...)`) + test app (bundled robot / frog / bear GLB, build button, piece
  count, first layer map, open the PDF). Instrumentation test builds the robot and checks the canonical fingerprint.
  CI: `connectedCheck` on the emulator.
- **P9.3** iOS: XCFramework from the `ios-device` + `ios-simulator` presets, Swift package wrapper, SwiftUI test app
  with the same screens, XCTest that checks the robot fingerprint on the simulator. CI: `xcodebuild test` on a
  simulator, `CODE_SIGNING_ALLOWED=NO`.
- **P9.4** Real device (user): Android phone over USB (`./gradlew installDebug`). iOS stays in the simulator
  (section 1). Write the exact steps into `ARCHITECTURE.md`; the user runs them. **Reel R6** (the bear built on an
  Android phone).
- **Gate P9:** both test apps build in CI; instrumentation / XCTest green; the user has run one build on a real
  Android phone.

### Fixture packing (FX1, after Gate P3, before P4)
Done 2026-12-23 (STATUS.md, "FX1 fixture packing"): 46 files; the text below is the task as planned.
`cpp/tests/parity_data` holds 937 files (9.7 MB) after P3.3, because every case has its own JSON file and every array its
own `.bin` file: `numeric` 237, `voxel_grids` 195, `shape_edits` 171, `voxels` 105, robot + frog + bear 103, the others
126. The three golden cases are about 70 % of the bytes, so this step is about the number of files, not the size.
- **Pack, do not drop:** far fewer files for all phases, for example one file per ported function that holds all its
  cases and arrays. Every case, value and tolerance stays (user, 2026-12-21).
- **Propose the format first** and wait for the user's yes. It must keep: at most 1 MiB per file (the pre-commit limit),
  `make_stage_fixtures.py --check` with the tolerances of D1 and D2 (`fixture_compare.py` finds them by file name
  today), a failure message that names the case, and the copy to the Android device. The GLB files that a loader test
  reads stay files.
- A refactor only: no library code, no new case, no changed value. The later phases (P4 on) write the new format.
- **Done when:** the number of cases and of metric lines per test is the same before and after, every value is the same
  as before the packing, a planted defect per test program still fails, and the file counts before and after are in
  STATUS.md.

### Compact fixture JSON (FX2, Sonnet, any time after P4.2, about half a day)
Done 2026-12-25 (STATUS.md, "FX2 compact fixture JSON"); the text below is the task as planned. FX2 was missing from the
table of 2.6; the heading said Sonnet and the user named Sonnet, so it was added to the Sonnet row.
User, 2026-12-24: the packs' `cases.json` files are pretty-printed (a shape takes 5 lines, a brick 10), so a golden
pack has 12 000 to 32 000 lines. Write them compactly instead: shapes and number lists on one line, one brick per line.
- A format change only: every case, value, tolerance and metric line stays; the C++ reader needs no change (JSON).
- The model files (`build_model.model.json`) stay byte for byte as Python writes them (the C++ test compares the text).
- **Done when:** the line counts before and after are in STATUS.md, `--check` passes, and the metric lines are the same.

### No cyclic library dependencies (FX3, Sonnet, after Gate P6, about half a day)
User, 2026-12-26: the macOS link prints `ld: warning: ignoring duplicate libraries: libitb_analysis.a, libitb_core.a,
libitb_numeric.a` (also in the unit and parity tests). CMake repeats a static library on the link line when the
libraries depend on each other in a cycle; the warning is harmless but the cycle is not wanted.
- Find the cycle (`cmake --graphviz`, or the `DEPENDS` of every `itb_add_module` and the headers each module includes),
  and break it by moving the shared code into the lower module or by turning a call into a parameter. Do not hide the
  warning with a linker flag.
- A refactor only: every test, metric line and tolerance stays; the module diagram and table of ARCHITECTURE.md follow.
- **Done when:** no module depends on one that depends on it, a macOS build prints no duplicate-library warning, and
  all tests pass on every platform.

### Clean-up before P8 (CL1, Sonnet, after Gate P7, about 1 day)
User, 2026-12-30: after Gate P7 and before P8.1, one clean-up step for everything found so far. A refactor only: no
output, metric line, fixture or tolerance changes; every test passes before and after, and the golden PDFs and model
files stay byte for byte the same. Split into CL1a / CL1b if one PR would pass about 400 changed lines (2.2).
Found by the Gate P7 review (a scan of `cpp/` and the "later cleanup" notes of STATUS.md):
- **Must (blocks a clean P8):**
  - FX3, the library cycle (section above): still not started although STATUS.md named it after Gate P6.
  - `golden_stock` exists twice: `cpp/tests/parity/full_build_fixture_test.cpp` and `cpp/tests/gate/golden_outputs.cpp`
    (Gate P7). Move it into `itb_golden_builds` (`golden_build.hpp`), next to `read_golden_build`.
- **Should (duplicated code, test side):**
  - The chain tests of Gates P3 to P5 (`voxel_chain_fixture_test.cpp`, `colour_chain_fixture_test.cpp`,
    `packing_chain_fixture_test.cpp`) keep their own copies of the colour and packing steps; since Gate P6 the library
    has them (`itb::pipeline`, `assign_voxel_colours`, `optimize_brick_placement`). Call the library and keep only the
    checks of the stages in between.
  - `read_file_bytes` (`model_fixture_test.cpp`) and the JSON file reader exist twice in `cpp/tests/parity`; the
    text readers of `picture_fixture.hpp` and the line counting of `full_build_fixture_test.cpp` (`lines_of`,
    `count_differing_lines`) belong with them in one shared test helper.
- **Should (duplicated code, library):**
  - `voxelize.cpp` has its own `is_filled`, which `filled_cells.hpp` (P3.3) covers.
  - `convolve.cpp` has its own `is_inside` / offset code, which `offset_cell` (P2.3b) covers.
- **Can (tools, Python):** the case-writing loop of `gap_fix_fixtures.py`, `colour_cleanup_fixtures.py` and
  `hand_edit_fixtures.py` is the same (one shared helper); both device test runners (`run_android_tests.py`,
  `run_ios_simulator_tests.py`) have their own `run_command_in_console`.
- **Not in CL1:** `apps/itb` is still the P0.7 thin slice (triangle count); P8.1 replaces it. Files near the 600-line
  limit (`base_fill.cpp` 599, `layer_map.cpp` and `base_packer.cpp` 564, `base_pieces.cpp` 561, `options_json.cpp`
  560) are within the rule; split one only when a later step has to grow it.
- **Done when:** FX3's own "done when", no duplicate above is left (or STATUS.md says why one stays), ctest and
  `run_all.py` pass on every platform, and `side_by_side.py bear` still prints "equal at E0 / E2".

### CI speed (CI1, any time after Gate P2, about 1 day)
A full CI run sometimes takes about 20 minutes. Not part of any gate; it must not block P3.1.
- **Measure first:** read the per-step times of the last few runs of every workflow from the GitHub REST API
  (`actions/runs/<id>/jobs`, no login needed) and write the slowest jobs and steps into STATUS.md. Known so far (run
  50527963528): test steps only (Windows Debug 3 min, iOS simulator 5 min 55 s, Android emulator 1 min 26 s); the
  build steps are not measured yet.
- **Then fix the biggest cost, one change at a time, and measure again.** Candidates, most likely first: a compiler
  cache (ccache, sccache on Windows); caches for pip, the Android SDK / emulator image and the Xcode simulator
  runtime; path filters so a docs-only or Python-only PR skips the Android, iOS and MSVC Debug jobs (the `cpp-passed`
  job must still report); a `concurrency` group that cancels a superseded run; Debug and Release as parallel jobs.
- **Needs the user's decision:** running the iOS simulator and the Android emulator only on `main` and on request
  for PRs (faster, but later feedback). No change to what the five platforms test.
- Workflow changes go to `notes/cpp_port/github/workflows/`; the user copies them to `.github/workflows/`.
- **Done when:** the times before and after are in STATUS.md and `cpp-passed` still needs every job that tests.

### P10 Finish (2 days)
- README section "C++ version" (build per platform with the presets, the `itb` command, the mobile test apps).
- `docs/cpp_port/ARCHITECTURE.md` final (modules and their diagram, data flow, parity levels, deviations).
- `THIRD_PARTY_NOTICES.md` complete; licence headers on ported algorithm files.
- CI: every C++ workflow is in the `needs` of `cpp-passed`, which is a required check (since P0.4).
- Update `CLAUDE.md` (C++ layout, commands, checks) and `docs/cpp_port/STATUS.md`.
- **Gate P10:** everything is on `main`, CI green on all platforms. **Reel R8** (the whole journey).

---

## 7. Instagram reel material

Follow the project skill `instagram-reel-image-to-bricks` for every reel and caption (first person but accurate,
never "I wrote all of it myself", never the GPU model name, no third-party figure, only real numbers from real
output, the required credits in every caption, text above y = 1650, about 45 s, 1080x1920).

### 7.1 What the agent does at a reel moment
1. Add an entry to `docs/cpp_port/REEL_LOG.md` (template in that file): date, step, what happened, the real numbers,
   and **what the user should record** (exact commands for a portrait terminal: `PS1='$ '`, clear screen, a new
   output folder, `time` around builds).
2. Save raw material the agent produced (build logs, CI log excerpts, benchmark tables, side-by-side pictures) to
   `private/reel_material/<Rn>/` (git-ignored). Use `tee` so the log is the real output.
3. For an error worth showing: keep the **real** compiler / clang-tidy / test output (unchanged), the fix (diff), and
   one sentence on why the check helped. Never stage an error just for the video, except the P0 "checks bite" test
   (planted on purpose, and the caption says so).
4. Draft the on-screen texts and the caption with the skill's caption recipe; the user decides what to post.

### 7.2 Planned reels
| Id | After | Idea | Real material |
|---|---|---|---|
| R1 | Gate P0 | "One CMake project, five platforms" | CI page with Windows, Linux, macOS, Android, iOS jobs going green (screen recording) |
| R2 | P0 "checks bite" + any later error | "Warnings are errors: what the compiler caught" | Real error output, the fix, the green re-run |
| R3 | Gate P2 | "Python and C++ give the same answer" | Split terminal: Python and C++ print the same sha256 |
| R4 | Gate P6 | "How much faster is C++?" | `time` of Python vs C++ on the same build, the benchmark table |
| R5 | Gate P7 | "First LEGO instructions made by C++" | PDF page flip, Python and C++ pages side by side |
| R6 | P9.4 | "The bear built on my phone" (Android) | Phone screen recording of the test app |
| R7 | Gate P8 | "Same bear, five platforms, identical pieces" | Fingerprint printed on each platform |
| R8 | Gate P10 | "Porting my LEGO tool to C++: the journey" | Clips from R1-R7, counts of tests and commits |
| R11-R14 | Part B | The model rewrite (see `MODEL_PLAN.md` section 7) | Cosine numbers, CPU timer, phone recording, precision side by side |

### 7.3 Running log of errors and surprises
Besides the planned reels, add an entry to the "Errors and surprises" section of `REEL_LOG.md` whenever something
is worth telling: a parity mismatch and its cause (e.g. round-half-to-even), a platform-only failure (FMA on arm64,
Windows file locks), a check that found a real bug. Keep each entry to 3 lines plus the path of the raw log.

---

## 8. Risks and what to do

| Risk | Sign | Action |
|---|---|---|
| Exact k-means / EDT tie order not reproducible | parity test fails on a few cells | Time box 1 day, write `DEVIATIONS.md`, ask: accept C++'s own goldens + invariants for that stage, or keep trying |
| `std::format` missing on a platform | P0 build fails | Ask before adding {fmt} |
| Float results differ on arm64 only | Android / iOS parity fails, desktop passes | Check `-ffp-contract=off` reached the target, look for `std::pow` / `std::exp` differences, replace by the exact formula Python uses |
| Python goldens re-frozen after a library bump | parity CI fails after a Dependabot PR | Re-run `make_stage_fixtures.py`, port the behaviour change, never edit expected files by hand |
| Phase runs over its estimate by more than 50 % | Status table | Tell the user with the reason and a new estimate |
| No real iOS device | iOS runs only in the simulator | Say "iOS simulator" in README texts and reels; no iOS speed or memory numbers |

---

## 9. Part B: pictures -> 3D model on the apps (the neural network)

Part B starts after Gate P1 and runs alongside P2-P9 in its own steps (M0-M9 of `MODEL_PLAN.md`). It uses the
same rules (sections 2 and 5).

### 9.1 What the current model step is, and why it is not ported as is
The Python step (`image_to_bricks/images_to_model/`, engine `trellis-proj`) runs:
1. background removal (rembg, u2net ONNX, Apache-2.0 weights);
2. **TRELLIS.2-4B** (Microsoft, MIT): DINOv3 ViT-L image features, then flow-matching transformers (4 billion
   parameters) that sample a sparse structure and structured latents over 12+ steps, decoded by a sparse 3D VAE
   (sparse convolutions through FlexGEMM / Triton kernels, sparse attention through xformers);
3. mesh extraction (`o_voxel.convert`), hole filling (CuMesh, CUDA), our clean step (solid rebuild, marching cubes,
   reduction), colour projection from all pictures (our code), licence package.

On the user's PC (RTX 50-series card): 107-117 s per model, peak 7.2 GiB GPU memory (private notes
`private/project_docs/trellis2-decision-criteria.md`). The upstream README asks for an NVIDIA GPU with 24 GB and Linux.

Why the original cannot simply be moved to phones:
- **Size:** 4 billion parameters are about 8 GB in fp16 and about 2 GB even at 4 bits; a phone has 8-16 GB RAM
  shared with the OS and GPU, and an app gets far less.
- **Operators:** sparse 3D convolution (FlexGEMM, Triton) and sparse / windowed attention have no Core ML, LiteRT,
  Vulkan or ExecuTorch delegate today; they would fall back to the CPU, or need hand-written Metal and Vulkan kernels.
- **Steps:** many full transformer passes per model (flow-matching sampling), so even a working port would take
  many minutes and overheat the phone.
- **LibTorch / ONNX export of the original** does not help either: the CUDA-only parts (FlexGEMM, xformers,
  CuMesh, o_voxel) do not export. Hence the decision in 9.2: rewrite the maths ourselves.

### 9.2 Decision (2026-12-03): our own C++ implementation of the model
We rewrite exactly the model step we use (same weights, same maths, our fixed configuration only) in C++ on the ggml
engine, so it runs on each device's own hardware (CPU, CUDA, Metal, Vulkan / OpenCL, later NPUs). Sparse 3D
convolution is composed from standard operations (gather -> matrix multiply -> scatter-add) and gets custom kernels
only where the profile says so. The step-by-step plan, metrics and tolerances are in
**`docs/cpp_port/MODEL_PLAN.md`** (steps M0-M9).

Kept as fallbacks, not planned work:
- **B-server:** apps send the pictures to the Python step on the user's Linux GPU machine (about 1 week, if the apps
  need models before M8 is done). Optional for this route: quantise the TRELLIS.2 transformer weights (int8, then
  4-bit; the sparse 3D layers stay as they are) to cut GPU memory and time. Keep it only if the must-pass shape
  criteria still pass, the LEGO-grid IoU vs today's models is >= 0.95 and peak GPU memory drops by >= 30 %.
- **TripoSR** (MIT, dense, smaller): only if M5 or M8 shows that TRELLIS.2 cannot reach its targets; it must pass the
  same criteria.

Not allowed: SF3D / SPAR3D (Stability AI Community License), Hunyuan3D (licence excludes the EU), RMBG-2.0 (CC BY-NC),
nvdiffrast / nvdiffrec / cubvh (NVIDIA research licence).
