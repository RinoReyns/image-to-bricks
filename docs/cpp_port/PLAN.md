# C++ port of image-to-bricks: execution plan

Written 2026-12-03. This is the plan an agent (Claude Sonnet) follows step by step. Read the whole file before the
first step, then work through the steps in order. Keep the **Status** table up to date: one line per finished step,
in the same commit as the step.

## Status

| Step | State | Commit | Model | Notes |
|---|---|---|---|---|
| P0.1 | done | branch `cpp/p0-1-skeleton` | Sonnet (Sonnet 5.5) | skeleton and CMake presets; linux-gcc and linux-clang (Release + Debug) 10/10 tests |
| P0.2 | done | branch `cpp/p0-2-format-lint` | Sonnet (Sonnet 5.5) | format and lint (clang-format, clang-tidy, gersemi, pre-commit); the pinned clang-tidy 23 found `#pragma once` and a missing trailing comma |
| P0.3 | done | branch `cpp/p0-3-desktop-ci` | Sonnet (Sonnet 5.5) | `cpp_ci.yml` + `cpp_desktop.yml`, Dependabot `gitsubmodule`; the Windows job runs on `windows-2022` |
| P0.4 | done | branch `cpp/p0-4-quality-ci` | Sonnet (Sonnet 5.5) | `cpp_quality.yml` (format and source rules, linux-tidy, linux-sanitize, linux-coverage, Doxygen), the `cpp-passed` job |
| P0.5 | done | branch `cpp/p0-5-android` | Sonnet (Sonnet 5.5) | `android-arm64` / `android-x86_64` presets (NDK r30), `cpp_android.yml`, `cpp/tools/run_android_tests.py` |
| P0.6 | done | branch `cpp/p0-6-ios` | Sonnet (Sonnet 5.5) | `ios-device` / `ios-simulator` presets, `cpp_ios.yml`, `cpp/tools/run_ios_simulator_tests.py`; iOS target 16.3 for `std::format` (user's yes 2026-12-05) |
| P0.7 | done | branch `cpp/p0-7-thin-slice` | Sonnet (Sonnet 5.5) | submodule cgltf v1.15, modules `mesh` and `cli`, program `itb`; cgltf's CVEs: affected functions not called, own bounds checks (user's yes 2026-12-05) |
| P0 checks bite | done | no commit (throw-away) | Sonnet (Sonnet 5.5) | throw-away planted errors: an unused variable and narrowing fail gcc, clang and tidy; 6 parameters fail tidy only |
| Gate P0 | done | `main` `8825762` | Opus (Opus 5.5) | CI green on `main` (user); `ARCHITECTURE.md` pins match the repo |
| P1.1 | done | branch `cpp/p1-1-stage-fixtures` | Sonnet (Sonnet 5.5) | `cpp/tools/parity/` (recording wrappers, fixture writer, `--check`), `cpp_parity.yml` |
| P1.2 | done | branch `cpp/p1-2-fixture-reader` | Sonnet (Sonnet 5.5) | `cpp/tests/parity/fixture.hpp` / `.cpp`, `itb/core/grid.hpp` (`Grid3D<T>`), submodule nlohmann/json v3.12.0 |
| P1.3 | done | branch `cpp/p1-3-model-json` | Sonnet (Sonnet 5.5) | `itb/core/model.hpp`, `model_json` (`model_to_json_text` / `parse_model_json_text`), `model_json.py` + `compare_builds.py` |
| Gate P1 | done | `main` `80ffa5d` | Opus (Opus 5.5) | CI green on `main` (user); the C++ model files of robot, frog, bear are byte for byte the files `model_json.py` writes |
| P1.4 | done | branch `cpp/gate-p1` (same PR as the Gate P1 docs, user's override of 2.2 on 2026-12-06) | Sonnet (Sonnet 5.5) | `make_stage_fixtures.py` also writes `build_model.model.json`; same PR as the Gate P1 docs (user's override of 2.2, 2026-12-06) |
| P2.1 | done | branch `cpp/p2-1-options` | Sonnet (Sonnet 5.5) | `itb/core/options.hpp`: every group of `options.py` as a struct with the same defaults; `option_defaults` fixture, `report.py` |
| P2.2 | done | branch `cpp/p2-2-stock` | Sonnet (Sonnet 5.5) | `itb/core/stock.hpp` + `stock.cpp` (loading half of `Stock.from_csv`), `csv_reader`, `ordered_counter.hpp` |
| P2.3a | done | branch `cpp/p2-3a-numeric` | Opus (Opus 5.5) | new module `itb::numeric`: `pairwise_sum` (numpy's pairwise sum, exact) and `std`-based integer helpers |
| P2.3b | done | branch `cpp/p2-3b-label-morphology` | Opus (Opus 5.5) | `itb::numeric`: `Structure`, `label`, morphology (erosion, dilation, fill holes), `convolve` |
| P2.3c | done | branch `cpp/p2-3c-edt` | Opus (Opus 5.5) | `distance_transform_edt_indices`: exact copy of scipy 1.18.1's algorithm (Maurer et al.), indices only |
| P2.3d | done | branch `cpp/p2-3d-gaussian` | Opus (Opus 5.5) | `gaussian_filter` of float64 grids (2D and 3D, all modes), scope agreed 2026-12-08; <= 1e-12 (D1) |
| P2.4 | done | branch `cpp/p2-4-random` | Opus (Opus 5.5) | random replicas: numpy `RandomState`, CPython `random.Random`, `random_double`, OpenCV RNG |
| P2.5a | done | branch `cpp/p2-5a-lab-float` | Opus (Opus 5.5) | OpenCV RGB -> Lab in float (`opencv_cube_root`, `opencv_power`, `OpenCvLabConverter`), Apache-2.0 code |
| P2.5b | done | branch `cpp/p2-5b-lab-inverse-bytes` | Opus (Opus 5.5) | OpenCV Lab -> RGB in float and uint8 RGB -> Lab (`OpenCvByteLabConverter`) |
| Gate P2 | done | `main` `7698991`; branch `cpp/gate-p2` | Opus (Opus 5.5) | CI green on `main` (run 50527963528): every P2 replica E0 on Windows, Linux x86_64 + arm64, macOS x86_64, Android and iOS x86_64; `gaussian_filter` <= 1e-12 (D1) |
| P3.1a | done | #57, `main` `b0056c7`; branch `cpp/p3-1a-glb-loading` | Sonnet (Sonnet 5.5) | `itb::mesh::load_mesh`: GLB with trimesh's rules (first mesh of the scene, node transform in float64) |
| P3.1b | done | #58, `main` `3f41a8f`; branch `cpp/p3-1b-rotate-scale` | Sonnet (Sonnet 5.5) | `rotate_mesh` (about the area-weighted centroid) and `scale_mesh`, trimesh's matrices and order |
| P3.2a | done | #60, `main` `5e9e3c5`, C++ CI run 50876844808; branch `cpp/p3-2a-voxelize-surface` | Opus (Opus 5.5) | trimesh's `voxelized(pitch).fill()`: `subdivide_to_size`, surface voxels, fill |
| P3.2b | done | #61, `main` `e0a81d2`, C++ CI run 50892599722; branch `cpp/p3-2b-voxelize-downsample` | Opus (Opus 5.5) | `reconnect_pieces`, `downsample_voxels`, `voxelize_mesh`, `hollow_to_shell`, `surface_mask` |
| P3.3 | done | #62, `main` `ddabf9e`, C++ CI run 51395558509; branch `cpp/p3-3-shape-edits` | Opus (Opus 5.6) | shape edits: `thicken_thin`, `widen_joints`, `thicken_sheets`, `add_prop`, `drop_cells_in_boxes`, `ground_overhangs`; Opus override of 2.6 (user, 2026-12-21) |
| Gate P3 | done | #63, `main` `d765768`, C++ CI run 51408249011 (result not checked, user 2026-12-23); branch `cpp/gate-p3` | Opus (Opus 5.5) | CI green on `main` at `ddabf9e` (16 of 16 jobs): the voxel grids of robot, frog, bear are E0 on every platform; PR merged without waiting for its CI (user, 2026-12-23) |
| CI1 | done | branch `cpp/fx1-fixture-packing` (PR #64, C++ CI run #115) | Sonnet (Sonnet 5.5) | a C++ CI run on a PR takes 9 min 39 s (was 17 to 23): Release only on desktop, ccache on Linux and Android, iOS simulator x86_64 only |
| FX1 | done | branch `cpp/fx1-fixture-packing` | Sonnet (Sonnet 5.5) | `parity_data` 937 -> 46 files: per folder `cases.json` + `arrays.<n>.bin` (at most 1 MiB each) |
| P4.1a | done | #65, `main` `c2ce460`; branch `cpp/p4-1a-closest-point` | Opus (Opus 5.5) | new module `itb::colours`: `closest_point_on_triangle`, `barycentric_weights`, nearest triangles (submodule nanoflann v1.10.0, D3) |
| P4.1b | done | #66, `main` `74a72d8`; branch `cpp/p4-1b-colour-lookup` | Opus (Opus 5.5) | `MeshColours`, `face_sample_points`, `sample_surface_rgb`, the missing-colour fill |
| P4.2 | done | #67, `main` `ea036b1`; branch `cpp/p4-2-palette-matching` | Opus (Opus 5.5) | palette matching: `opencv_kmeans`, `PaletteMatcher`, colour boost, `cluster_to_lego`, region growing; one PR (user, 2026-12-24) |
| P4.3a | done | #68, `main` `e724a1a`; branch `cpp/p4-3a-gap-fixes` | Opus (Opus 5.5) | gap fixes: `open_gaps`, `fill_pinholes`, `join_corners`, `fix_gaps_and_pinholes`; P4.3 split in three PRs (user, 2026-12-24) |
| P4.3b | done | #69, `main` `c741d65`; branch `cpp/p4-3b-colour-cleanup` | Opus (Opus 5.5) | colour clean-up: `despeckle`, enclaves, `snap_all`, `clear_strays`, smoothing, region absorbing, aliases |
| P4.3c | done | #70, `main` `e95c1d4`; branch `cpp/p4-3c-hand-edits` | Opus (Opus 5.5) | hand edits (fur ovals, paints, cape carve) and `finish_colours`; Python `band_index` in exact integers first (user's yes, 2026-12-25) |
| Gate P4 | done | #71, `main` `30d348e`; branch `cpp/gate-p4` | Opus (Opus 5.5) | CI on `main` at `e95c1d4` green on the user's word; 1243 metrics, 0 outside tolerance; the parity report is in every job summary |
| FX2 | done | #72, `main` `d78d014`; branch `cpp/fx2-compact-fixture-json` | Sonnet (Sonnet 5.5) | the `cases.json` of the 19 packs written compactly (`compact_json.py`): 104 396 -> 21 622 lines |
| P5.1 | done | #73, `main` `239dd2b`; branch `cpp/p5-1-layer-packer` | Opus (Opus 5.5) | new module `itb::packing`: `pack_layer_staggered`, `brick_band`, `harmonize_bands` |
| P5.2 | done | #74, `main` `9afdb65`; branch `cpp/p5-2-assembly-placement` | Opus (Opus 5.5) | new module `itb::analysis` (`analyse_graph`); in packing: `Assembly`, `score`, `find_issues`, `RetileSetting`, `placement` |
| P5.3 | done | #75, `main` `1ea5a0f`; branch `cpp/p5-3-joint-retile-tie-repair` | Opus (Opus 5.5) | `PythonSet` (CPython's set order); `sample_tilings`, `RetileJob`, tie `repair` |
| P5.4 | done | #76, `main` `c57dd27`; branch `cpp/p5-4-anchor-merge-cleanup` | Opus (Opus 5.5) | `anchor_floating_pieces`, `merge_plates`, `cleanup`; `piece_cells`, `owner_grid`, `build_contacts` |
| SP1 | done | #77, `main` `96a8a49`; branch `cpp/speed-step` | Sonnet (Sonnet 5.5) | speed step: fixture tool 96 s -> 46 s, tie_repair fixture test 183 s -> about 50 s, linux-tidy ccache |
| P5.5 | done | #78, `main` `941995b`; branch `cpp/p5-5-l-pieces-accents` | Opus (Opus 5.5) | L pieces, accents, `accent_merge`; the stock ledger follows L pieces |
| Gate P5 | done | merged to `main` (user, 2026-12-26; CI assumed green by the user; #79, merge commit not read yet); branch `cpp/gate-p5` | Opus (Opus 5.5) | merged to `main` (user, 2026-12-26; #79); `PackingChainFixture`: the whole packing chained in C++ is E0 for robot, frog, bear |
| P6.1-P6.3 | done | merged (#80, `main` `2e75898`); branch `cpp/p6-1-base-stand` | Sonnet (Sonnet 5.5) | new module `itb::base`: stand, base pieces, packer, layout, ties, fill |
| P6.4 | done | branch `cpp/p6-4-stability` | Opus (Opus 5.5) | `itb::analysis`: `stability_check`, `stability_rows`, our own port of qhull 2020.2's 2-D hull (bit for bit) |
| P6.5 | done | #82, `main` `89cdd89`; branch `cpp/p6-5-build-order` | Sonnet (Sonnet 5.5) | `itb::analysis`: `plan_build`, `find_hanging_groups`, `allocate_owned_pieces`, `ownership_by_layer` |
| Gate P6 | done | branch `cpp/gate-p6` | Opus (Opus 5.5) | new module `itb::pipeline` (`build_model`, `optimize_brick_placement`): the model files of robot, frog, bear are byte for byte Python's |
| P7.1 | done | #94, `main` `d084721`; branch `cpp/p7-1-csv-writers` | Sonnet (Sonnet 5.5) | new module `itb::instructions`: `CsvText`, the inventory, owned-layers, stock-report and buy-list CSV writers (E0) |
| P7.2 | done | #95, `main` `223c10c`; branch `cpp/p7-2-raster` | Sonnet (Sonnet 5.5) | `RgbImage` (8-bit RGB raster, Pillow's rules), `png_writer`, text drawing (stb_truetype) |
| P7.3 | done | #96, `main` `275697f`; branch `cpp/p7-3-views` | Sonnet (Sonnet 5.5) | `view_sides`, layer maps, `elevation`, flat views, `map_legend` |
| P7.4 | done | #97, `main` `7a134c8`; branch `cpp/p7-4-step-pictures` | Opus (Opus 5.5) | step pictures, sub-assembly pictures, isometric render (the PDF moved to P7.5, the `--debug` images dropped; user, 2026-12-29) |
| P7.5 | done | #98, `main` `3822cbd`; branch `cpp/p7-5-instruction-pdf` | Opus (Opus 5.5) | the instruction PDF with libharu v2.4.6 and zlib (submodules `itb::haru`, `itb::zlib`): cover, parts tables, layer and sub-assembly pages |
| Gate P7 | done | #99, `main` `e16283e`; branch `cpp/gate-p7` | Opus (Opus 5.5) | user's visual yes on the bear (2026-12-30): CSV identical, 145 pictures, 64 PDF pages, equal at E0 / E2; `itb_golden_outputs` (replaced by `itb` in P8.1), `side_by_side.py` |
| FX3 | done | #100, `main` `f4d71ef`; branch `cpp/cl1-fx3-clean-up` (same PR as CL1, user's override of the CL1a / CL1b split, 2026-12-30) | Sonnet (Sonnet 5.5) | no include cycle exists; the macOS warning came from `DEPENDS` lists in alphabetical order (CMake repeats a library listed before one it depends on): every list is now dependents first and `itb_check_link_order` fails the configure step otherwise; graph before and after in STATUS.md |
| CL1 | done | #100, `main` `f4d71ef`; branch `cpp/cl1-fx3-clean-up` | Sonnet (Sonnet 5.5) | `golden_stock` and the file readers shared, the chain tests of Gates P4 and P5 call the library (`map_to_palette`, `pack_figure_with_stand` / `finish_placement`), `voxelize.cpp` and `convolve.cpp` use `is_filled` / `offset_cell`, one case-writing helper for 7 fixture tools, one console runner; docs cut: STATUS.md 192 -> 18 KB, PLAN.md 157 -> 90 KB, old text in `archive/` |
| CL2 + P8.1 | done | #101, `main` `96d0511`; branch `cpp/p8-1-itb-cli` (one PR, user's choice 2026-12-31) | Sonnet (Sonnet 5.5) | the program `itb` with all 88 options of `model_to_bricks.py` (+ C++-only `--save-model-json`), CLI11 v2.7.2 as a submodule; `--help` of Python and C++ lists ~20 common options first and the rest under "expert options" (nothing removed: the private Puss in Boots runs use nearly all); `--base-seed` 0 .. 2^31 - 1 in both; shape-edit log lines, `--boxes-for-studs`, `--stock`, run_log.txt; `side_by_side.py` runs `itb`; `itb_golden_outputs` is gone; small fixture `cli_options.json` (8 KB, generated) |
| P8.2 | done | #102, `main` `6a29871`; branch `cpp/p8-2-compare-builds` (one PR, user's choice 2026-12-31) | Opus (Opus 5.5) | `compare_builds.py --itb`: the 4 golden cases and the 9 option sets built by Python and by `itb`, pieces, CSV files, logs, picture files and PDF text all equal (13 of 13); every log line of Python in `itb` (listed exceptions in ARCHITECTURE.md, "Log comparison"), the stability CSV and report; canonical fingerprint test (picosha2) on all platforms; `report.py --require`; CI job `builds` in `cpp_parity.yml` |
| P8.3 | done | #103, `main` `9e0d751`; branch `cpp/p8-3-gate-p8` (one PR with Gate P8, user's override 2026-12-31) | Opus (Opus 5.5) | `benchmark.py` (+ `process_measure.py`): median of 5 runs and peak memory, Python and `itb`, robot, frog, bear and the bear at 16 studs; info only (cloud: bear 3.6x, 16-stud bear 319 MB) |
| Gate P8 | done | #103, `main` `9e0d751`; branch `cpp/p8-3-gate-p8` (with P8.3) | Opus (Opus 5.5) | 13 of 13 builds equal (E0, pictures / PDF E2), logs equal except the listed exceptions, fingerprints 0 on linux-gcc; `macos-arm64` tried and off again (no GitHub runner, user's decision 2026-12-31); CI of #103 green on the five platforms (macOS on x86_64) |
| P9.1 | done | #104, `main` `8bc3f24`; branch `cpp/p9-1-c-api` | Sonnet (Sonnet 5.5) | `itb_capi.h`: `itb_build`, `itb_last_error`; module `itb::capi` (`apps/capi`) and the shared library `itb_capi` (desktop) for Python's ctypes (`cpp/tools/itb_capi.py`); options JSON read by the command line's own code; `run_build` returns the model's size |
| P9.2 | done | #105, `main` `389cd8c`; branch `cpp/p9-2-android` | Sonnet (Sonnet 5.5) | `cpp/platforms/android`: Gradle project with the library module (CMake, JNI over `itb_capi.h`, Kotlin `ImageToBricks.build`) and a Compose test app (layout approved by the user as a mock-up before the code); instrumentation test: robot fingerprint; `cpp_android.yml` now builds through Gradle once per ABI (C++ tests and `connectedCheck` on the emulator), `security.yml` (CodeQL for C++ and Python, dependency review, pip-audit off until the pillow and filelock bump); C++-only option `--font-dir` |
| P9.2b | done | #110, `main` `37a13a4`; branch `deps/bump-pillow-audit` (one PR, user's request 2027-01-01) | Sonnet (Sonnet 5.5) | pillow 12.3.0 -> 13.0.0, filelock 4.2.12 -> 4.3.0 (`requirements*.txt`, `lock/images_to_model`), mypy 2.4.1 -> 2.5.0, ruff 0.17.6 -> 0.17.8; golden outputs re-frozen (only the pillow version in the environment files changed, every piece list and CSV identical); pip-audit job of `security.yml` on again |
| P9.3 | done | #111, `main` `cd1079d`; branch `cpp/p9-3-ios` | Sonnet (Sonnet 5.5) | `cpp/platforms/ios`: XCFramework `ItbCapi` (one merged static library, presets `ios-device` + `ios-simulator`, `cpp/tools/build_ios_packages.py`), Swift package `ImageToBricks` (`ImageToBricks.build`, `OptionValue`, `ModelFingerprint`; XCTest: robot fingerprint), SwiftUI test app from an XcodeGen `project.yml` (layout approved as a mock-up before the code); new job `swift` in `cpp_ios.yml`; PLAN clean-up: section 3.2 (CrossPlatformVstHost) dropped, risks of section 8 that are settled removed |
| P9.2c | done | #112, `main` `444cce9`; branch `cpp/p9-2c-android-look` (one PR, user's request 2027-01-01) | Sonnet (Sonnet 5.5) | Android test app after the first run on the Nothing Phone (2): dark brick-coloured theme, app icon, the warning text, four drawn and four flat views instead of the first layer map, a line of help under every option, a Stand switch, the Pieces / Layers counts apart (mock-up approved first) |
| P9.4 | done | no commit (the user's run; steps in ARCHITECTURE.md "Android app on a real phone") | user | robot built on a Nothing Phone (2), 2027-01-01: 1.8 s, 392 pieces, 46 layers; Reel R6 (the bear) still to film |
| Gate P9 | done | branch `cpp/gate-p9` (docs only) | Opus (Opus 5.5) | both test apps build in CI (`cpp_android.yml` `assembleDebug` + test APKs, `cpp_ios.yml` job `swift`); instrumentation (`connectedCheck`, robot fingerprint) and XCTest (package and app, robot fingerprint) green in the CI of #111 and #112 (user's word); the user ran the robot on a real Android phone (P9.4); the model rule caught a Sonnet start (user switched to Opus) |
| P10 | done | #114, `main` `b82ba2f`; #115 (build guide, macOS fixes), `main` `3a0c7a3`; branch `cpp/p10-finish` (docs, one PR, user's request 2027-01-01) | Sonnet (Sonnet 5.5) | README "C++ version" (short) + `docs/BUILD_CPP.md` (build and run per platform), ARCHITECTURE final (diagram with the C API and apps, data flow, parity levels), `THIRD_PARTY_NOTICES.md` (CLI11, stb, nanoflann, Qhull, ported algorithms), SPDX + origin line on 33 ported files, CLAUDE.md; `cpp-passed` needs checked; P10.1 on the user's Mac (2027-01-02): ctest 1032 of 1032, 3002 metrics in tolerance, 13 of 13 builds equal |
| Gate P10 | done | branch `cpp/gate-p10` (docs only) | Opus (Opus 5.5) | CI green on `main` `3a0c7a3` (user's word); cloud linux-gcc 1032 of 1032 tests, 3002 metrics in tolerance; `cpp-passed` needs all six C++ workflows; docs fixed to match the code (nanoflann 2.1.1, nlohmann/json compiled in, `licenses/` complete, macOS universal preset, desktop CI Release only, CLAUDE.md push rule); Reel R8 material in REEL_LOG.md |
| P11 | not started | after Gate P10, only on the user's go | Sonnet (P11.1-P11.3), Opus (Gate P11) | Python removal: one engine (`itb` and the C API), see section 6 |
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
- A polished mobile app (real UI, 3D viewer, instruction browser). **User decision**, after P9. Idea noted by the
  user (2027-01-01): change the brick colours from the app.
- Running on a real iOS device (decision 2026-12-05): iOS is compiled for device and tested in the simulator only
  (CI, optionally a local Mac), without app signing. Nothing is claimed about real iOS hardware, speed or memory.

**Python is the reference.** Do not change the behaviour of the Python package to make the port easier. New Python
code is allowed only under `cpp/tools/` (parity tools) and must pass the project's strict ruff + mypy rules. This holds
until P11 (Python removal, the last step), when the C++ build becomes the only engine.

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
- Anything needs a new dependency that is not in section 3.2, a new check exception, a licence question, or a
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
6. Update `docs/cpp_port/STATUS.md` (public: the step's section, decisions, open items) and, only for private notes,
   `private/project_docs/cpp_port_status_private.md` (git-ignored, never committed). Never the claude.ai Project.
7. When a check (mostly CI: clang-tidy 23, MSVC, libc++, Doxygen, vulture) failed on something the step's own checks
   did not catch, add the trap and the way to avoid it to `docs/cpp_port/CHECK_LESSONS.md` in the same PR.

### 2.6 Which model does which step (HARD REQUIREMENT)
Some steps need exact replicas of numeric libraries or careful design; others are setup work. Each step has one
required model:

| Model | Steps |
|---|---|
| **Sonnet** | P0.1-P0.7, P0 checks bite, P1.1-P1.4, P2.1, P2.2, P3.1, P3.3, P6 (except stability), P7.1-P7.3, P8.1, P8.3, P9.1-P9.4, P10, P11.1-P11.3, CI1, FX1, FX2, FX3; MODEL_PLAN M3, M8 |
| **Opus** | P2.3-P2.5 (SciPy, random and OpenCV replicas), P3.2 (voxelising), P4.1-P4.3 (colours, k-means), P5 (all packing steps), P6 stability, P7.4 (step pictures, PLAN said PDF), P7.5 (PDF), P8.2 (full parity), every gate review (end of each phase, Gate P11 included), every entry in `DEVIATIONS.md`; MODEL_PLAN M0-M2, M4-M7, M9 |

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
  CMakePresets.json           every platform and check as a preset (section 3.3)
  .clang-format  .clang-tidy  .clangd
  cmake/
    ItbCompilerWarnings.cmake   itb_set_warnings(target): the warning flags of 5.2 as errors
    ItbFloatingPoint.cmake      itb_set_float_rules(target): no FMA contraction, no fast-math (4.4)
    ItbSanitizers.cmake         ASan + UBSan for the sanitize preset
    ItbCoverage.cmake           gcov flags + gcovr target for the coverage preset
    ItbStaticAnalysis.cmake     CMAKE_CXX_CLANG_TIDY for the tidy preset
    ItbThirdParty.cmake         adds third_party/ targets as SYSTEM (their warnings never fail our build)
    ItbModule.cmake             itb_add_module(name SOURCES ... DEPENDS ...): one call per library module
  third_party/                 git submodules, pinned to release tags (3.2)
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

### 3.2 Toolchain and dependencies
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

### 3.3 Presets (`cpp/CMakePresets.json`)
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
   fixed text format) of the three golden builds and compares it with `cpp/tests/parity_data/golden/<case>.fingerprint.txt`.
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
| P8 builds | each golden case and option set built by `model_to_bricks.py` and by `itb` (`compare_builds.py --itb`): piece fingerprint, every CSV file (stability CSV included), picture files present, PDF page count and text | entries differing | 0 |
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
  exception to "submodules pinned to release tags" (3.1, 3.2), decided with the user 2026-12-20.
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
- **P0.4 quality CI** `cpp_quality.yml`: `linux-tidy`, `linux-sanitize`, `linux-coverage` (gcovr thresholds of 3.3),
  format check, Doxygen with warnings as errors, `check_source_rules`. Presets and `ItbSanitizers` / `ItbCoverage`
  cmake files in the same PR (`ItbStaticAnalysis` and `linux-tidy` came with P0.2). `cpp_ci.yml` gets the job
  `cpp-passed` (`if: always()`, fails unless every workflow in its `needs` succeeded) and runs on every pull request;
  it is the C++ check that branch protection requires (user adds it after the merge).
  Every later platform workflow (P0.5, P0.6, `cpp_parity.yml`) is added to the `needs` of `cpp-passed`.
- **P0.5 Android** presets `android-arm64` / `android-x86_64`, `cpp_android.yml`: NDK setup, both ABIs, emulator
  runner (KVM), `adb push` the GoogleTest binaries + test data, run them with `adb shell`. Dependabot: `gradle` comes
  with the Gradle project (P9.2, done).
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
  D1, `DEVIATIONS.md`). **Reel R3** (first identical hash). Passed 2026-12-19 (archive/STATUS_history.md, "Gate P2 review").

### P3 Mesh (3 days)
- **P3.1a** (done) GLB loading with node transforms, vertex colours, UV + base colour texture (stb_image).
- **P3.1b** (done) rotate (about the centroid, as `rotate_mesh`), scale to target studs with the Z stretch.
- **P3.2a** (done) Voxelise the surface: trimesh `subdivide_to_size` + `voxelize_subdivide` + fill.
- **P3.2b** (done) Supersampling + `downsample_voxels` (thin rule, box, reconnect),
  `voxelize_mesh`; `voxels_to_lego_units` (hollow, shell); `surface_mask`.
- **P3.3** (done) `shape_edits` (`thicken_thin`, `widen_joints`, `thicken_sheets`,
  `add_prop`), `drop_cells`, `ground_overhangs`. `fix_gaps_and_pinholes` of `shape_edits` moved to P4.3 (user,
  2026-12-21): it calls the clean-up rules of P4.3 and `fill_from_nearest` of P4.1.
- **Gate P3:** the voxel grids of all three golden cases E0. Passed 2026-12-23 (archive/STATUS_history.md, "Gate P3 review").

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
- **Gate P4** (passed 2026-12-25, archive/STATUS_history.md "Gate P4 review"): colour grids of all three golden cases E0.

### P5 Packing (6–8 days, the largest phase)
Port in dependency order, each with parity tests: `layer_packer`, `assembly`, `retile_setting`, `placement`,
`joint_retile`, `tie_repair`, `anchor_floating`, `merge_plates`, `cleanup`, `l_pieces`, `accents`, `accent_merge`.
P5.1 is `layer_packer`. The rest is grouped into four steps (user's choice, 2026-12-25), in order: P5.2 `assembly`,
`retile_setting`, `placement`; P5.3 `joint_retile`, `tie_repair` (650 lines in Python: split into files <= 600 lines);
P5.4 `anchor_floating`, `merge_plates`, `cleanup`; P5.5 `l_pieces`, `accents`, `accent_merge`.
P5.1 `layer_packer` done (2026-12-25, archive/STATUS_history.md "P5.1 layer packer"). P5.2 done (2026-12-25, archive/STATUS_history.md "P5.2
assembly, retile_setting and placement"): `placement` there is the figure packing only; the stand waits for P6.
P5.3 done (2026-12-25, archive/STATUS_history.md "P5.3 joint_retile and tie_repair"): `repair` without the 1x1 clean-up
(`cleanup_small`, P5.4); the C++ copies CPython's set order where tie_repair.py walks a set. P5.4 done (2026-12-25,
archive/STATUS_history.md "P5.4 anchor_floating, merge_plates and cleanup"): with it `repair` runs `cleanup_small`. P5.5 done
(2026-12-26, archive/STATUS_history.md "P5.5 l_pieces, accents and accent_merge"): every module of P5 is ported.
- **Gate P5:** piece lists after packing and repair E0 for the three golden cases and the `run_diff` option sets.
  Passed (2026-12-26, archive/STATUS_history.md "Gate P5 review"): `PackingChainFixture` chains the whole packing in C++.

### P6 Base and analysis (4 days)
Split (user, 2026-12-26): P6.1-P6.3 one PR (`stand`, `base_pieces`, `base_packer`, `base_layout`, `base_ties`, `base_fill`; done), P6.4 `stability` (Opus; done), P6.5 `build_order` + `owned_layers` (done), then Gate P6 (done).
`stand` (incl. the RandomState waves, `LegacyRandomState` of P2.4), `base_pieces`, `base_packer`, `base_layout` (`--base-layout` file),
`base_ties`, `base_fill`, `stability` (2-D convex hull of our own; same numbers as scipy `ConvexHull` area and
inclusion tests), `build_order`, `owned_layers`.
- **Gate P6:** full model E0: `compare_builds.py` passes for robot, frog, bear (fingerprint, inventory, stock report).
  **Reel R4** (Python vs C++ time on the same bear build, real `time` output).
  Passed (2026-12-26, archive/STATUS_history.md "Gate P6 review"): `itb::pipeline::build_model` writes the golden model files byte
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
- **P8.1** (done 2026-12-31 with CL2, STATUS.md "P8.1 + CL2"; the text below is the task as planned; the stability CSV / console report and the log lines beyond the shape edits come with P8.2) `itb` with every option of `model_to_bricks.py` (same names, defaults, validation messages; CLI11 cannot
  reproduce argparse's exact usage text: the option name and the reason must match). The log lines of the shape edits
  (`shape_edits.py`, `pipeline.py`) and `drop_cells.format_box` come here too (P3.3).
  `--base-seed`: today Python accepts any int and numpy fails only for a seed outside 0 .. 2^32 - 1 when zones are
  drawn, while C++ `BaseOptions::zone_seed` is an `int`. Plan (user, 2026-12-08): limit `--base-seed` in Python to
  0 .. 2^31 - 1 with a clear message (a small Python change with its test, before or with P6 / P8.1), and give the C++
  option the same check.
- **P8.2** (done 2026-12-31, STATUS.md "P8.2"; the text below is the task as planned) `compare_builds.py` over all golden cases and the `run_diff` / `run_diff_extra` / `run_diff_pdf` option
  sets: pieces, CSVs, logs. CI job `cpp_parity.yml` runs it on every push. Also the cross-platform canonical
  fingerprint test (4.1, level 3) with picosha2 and `cpp/tests/parity_data/golden/<case>.fingerprint.txt`.
  From Gate P2: `report.py` gets the list of metrics a run must print (a test that is filtered out or stops before its
  metric line now still gives "all ok"), and the stock loading note, which `stock_fixture_test.cpp` holds as text copied
  from Python's output, comes from the recorded log lines (the P8 log comparison) instead.
- **P8.3** (done 2026-12-31, STATUS.md "Gate P8 review"; the text below is the task as planned) Benchmarks:
  `cpp/tools/parity/benchmark.py` times Python and C++ on the three cases (5 runs, median).
- **Gate P8** (done 2026-12-31, STATUS.md "Gate P8 review"): every case E0 (pictures / PDF E2), logs equal except the listed exceptions. Cross-platform fingerprint
  test green on all five platforms. **Reel R7** (same bear, five platforms, identical pieces).

### P9 Android and iOS (5–6 days)
- **P9.1** C API (`itb_capi.h`): `itb_build(const char* glb_path, const char* options_json, const char* outdir)` ->
  result JSON (piece count, layer count, files written, warnings) and `itb_last_error()`. Options JSON uses the CLI
  option names, parsed by the same code as the CLI (no second option list). Unit tests on desktop.
  Done as planned, with these choices (user, 2026-12-31): the strings the library returns belong to it and stay valid
  until the next call of the same thread (no `itb_free_string`); the JSON keys are the option names with or without the
  leading dashes, `true` is a flag, an array is a list option or a pair; `--outdir` is the third argument. The user also
  wants the C API to run Python (ctypes), so P9.1 builds a shared library `itb_capi` on the desktop and
  `cpp/tools/itb_capi.py` (its test is skipped when the library is not built); `CMAKE_POSITION_INDEPENDENT_CODE` is on.
- **P9.2** Android: `cpp/platforms/android` Gradle project: library module (CMake through `externalNativeBuild`,
  JNI wrapper, Kotlin API `ImageToBricks.build(...)`) + test app (bundled robot / frog / bear GLB, build button, piece
  count, first layer map, open the PDF). Instrumentation test builds the robot and checks the canonical fingerprint.
  CI: `connectedCheck` on the emulator.
  Done as planned, with these choices (user, 2027-01-01): the layout was drawn as a mock-up first and approved; the app
  loads any GLB (system file picker) and has robot / frog / bear bundled as ready samples; the PDF opens in an external
  viewer; the Android code keeps the C API (JNI could call C++ directly, the C API is shared with iOS and Python); CodeQL
  (C++ and Python), a dependency review and pip-audit (on again since P9.2b) are added to this PR (`security.yml`), and Dependabot gets the `gradle` ecosystem.
  The font of the pictures is read from a file, so the C++-only option `--font-dir` names its folder (the library copies
  the bundled font to the app's files folder).
- **P9.3** iOS: XCFramework from the `ios-device` + `ios-simulator` presets, Swift package wrapper, SwiftUI test app
  with the same screens, XCTest that checks the robot fingerprint on the simulator. CI: `xcodebuild test` on a
  simulator, `CODE_SIGNING_ALLOWED=NO`.
  Done as planned, with these choices (user, 2027-01-01): the layout was drawn as a mock-up first and approved (the same
  screens as Android: model and samples, options, running, result, error); the Xcode project of the app is made by
  XcodeGen from `project.yml` (no `.pbxproj` in git); the library is one merged static library (`libtool -static`, in the script) in the
  XCFramework, because a Swift package links one binary; the tests of the package read the repository files through
  `#filePath` (the simulator reads the Mac's files), so no fixture is copied or added.
- **P9.4** Real device (user): Android phone over USB (`./gradlew installDebug`). iOS stays in the simulator
  (section 1). Write the exact steps into `ARCHITECTURE.md`; the user runs them. **Reel R6** (the bear built on an
  Android phone).
  The user ran it on a Nothing Phone (2) on 2027-01-01: the robot built in 1.8 s, 392 pieces, 46 layers (steps in
  `ARCHITECTURE.md`, "Android app on a real phone"). Reel R6 (the bear) is still to film.
- **P9.2c** (done 2027-01-01, #112, `main` `444cce9`) Android app look, after that first run (user, 2027-01-01): the warning text instead of "1 warnings", four
  drawn and four flat views (front, back, left, right) instead of the first layer map, a dark theme, a line of help
  under each option, an app icon (an adaptive icon: a corgi whose right half is built of bricks, on teal, user's idea), a Stand switch (the robot warned "unstable without a base" and the app had no way to add one) and
  the Pieces / Layers counts side by side (they ran together as "39246"). Layout drawn as a mock-up first and approved.
  Idea for later, not in this step (user): an option to change the brick colours from the app.
- **Gate P9** (done 2027-01-01, STATUS.md "Gate P9 review"): both test apps build in CI; instrumentation / XCTest green; the user has run one build on a real
  Android phone.

### Fixture packing (FX1, after Gate P3, before P4)
Done 2026-12-23 (archive/STATUS_history.md, "FX1 fixture packing"): 46 files; the text below is the task as planned.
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
Done 2026-12-25 (archive/STATUS_history.md, "FX2 compact fixture JSON"); the text below is the task as planned. FX2 was missing from the
table of 2.6; the heading said Sonnet and the user named Sonnet, so it was added to the Sonnet row.
User, 2026-12-24: the packs' `cases.json` files are pretty-printed (a shape takes 5 lines, a brick 10), so a golden
pack has 12 000 to 32 000 lines. Write them compactly instead: shapes and number lists on one line, one brick per line.
- A format change only: every case, value, tolerance and metric line stays; the C++ reader needs no change (JSON).
- The model files (`build_model.model.json`) stay byte for byte as Python writes them (the C++ test compares the text).
- **Done when:** the line counts before and after are in STATUS.md, `--check` passes, and the metric lines are the same.

### No cyclic library dependencies (FX3, Sonnet, after Gate P6, about half a day)
Done 2026-12-30 inside CL1 (STATUS.md, "CL1 + FX3"); the text below is the task as planned.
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
Done 2026-12-30 together with FX3, one PR (user's override of the CL1a / CL1b split; STATUS.md, "CL1 + FX3"); the text below is the task as planned.
User, 2026-12-30: after Gate P7 and before P8.1, one clean-up step for everything found so far. A refactor only: no
output, metric line, fixture or tolerance changes; every test passes before and after, and the golden PDFs and model
files stay byte for byte the same. Split into CL1a / CL1b if one PR would pass about 400 changed lines (2.2).
Found by the Gate P7 review (a scan of `cpp/` and the "later cleanup" notes of STATUS.md (now in the archive)):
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
- **Done in P10 (2027-01-01):** all items above and P10.1. Licence headers (user's choice): ported files only, a two-line
  comment (`SPDX-License-Identifier: GPL-3.0-or-later` and the origin with its licence); `cpp-passed` already needed
  `changes, desktop, quality, android, ios, parity`.
- **P10.1 (done 2027-01-02, result in STATUS.md)** macOS arm64 on a local Mac (user, 2026-12-31; after everything else of Part A, because the CI job stays
  off for lack of GitHub runners, user's decision at Gate P8): build with the `macos` preset (arm64), run ctest, `report.py --require`
  and `compare_builds.py --itb`, write the result to STATUS.md. Repeat from time to time (after a toolchain or
  dependency update, before a release) and whenever GitHub has arm64 runners again, turn the CI job back on.
- **Gate P10:** everything is on `main`, CI green on all platforms. **Reel R8** (the whole journey).
- **Done (2027-01-02):** P10.1 on the user's Mac (in #115); Gate P10 passed (STATUS.md "Gate P10 review").

### P11 Python removal (last step of the port; user, 2026-12-31)
Goal: one engine. After Gate P10 the brick step runs only in C++; Python calls it through the C API
(`cpp/tools/itb_capi.py`) where it still needs it. The step starts only when the user says go, and only after the
user has run the real builds they care about (the private Puss in Boots runs) with `itb` and found them equal.
- **P11.0** (before anything is deleted, while Python still runs) Three-way benchmark for a reel: the same cases built by the
  Python pipeline, by `itb`, and by Python through the C API (`cpp/tools/itb_capi.py`). Add the C API side to
  `benchmark.py` (a third column: time, peak memory, and the build equal to `itb`), info only, not in CI. The C API and
  `itb` run the same code, so they should be about equal; both should beat Python (bear 3.6x in the cloud). Write the
  table to STATUS.md. **Reel R9** ("Python vs C++ vs C++ from Python").
- **P11.1** List what depends on the Python brick step: the parity tools (`compare_builds.py`, `side_by_side.py`,
  `benchmark.py`, the fixture recorders), the Python tests (`tests/run_all.py`, `test_golden_builds.py`), `CLAUDE.md`,
  the README, CI (`ci.yml`, `cpp_parity.yml`). Decide with the user which golden files and fixtures stay (the recorded
  `parity_data` and the public expected CSV / fingerprint files stay: they are the reference after Python is gone).
- **P11.2** Move what is still needed (`tools/colorize_mesh.py`, `my_bricks_catalog/`, the model step of Part B) so
  that it does not import `image_to_bricks` brick code; `model_to_bricks.py` becomes a thin script that calls `itb`.
- **P11.3** Delete the Python brick pipeline (`image_to_bricks/` modules that `itb` replaces) and its tests, the
  parity jobs that need Python to record or compare, and the dead options; keep `git` history as the reference (tag
  `python-reference` before the deletion).
- **Gate P11:** `itb` and the C API are the only brick engine; CI green on all platforms; the golden builds still
  match the committed expected files; README and `CLAUDE.md` describe the C++ layout. Model: Sonnet for P11.1-P11.3,
  Opus for the gate review (2.6). Not started before the user's go.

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
| R9 | P11.0 | "Python vs C++ vs C++ called from Python" | Table of time and memory, same bear, three ways |
| R11-R14 | Part B | The model rewrite (see `MODEL_PLAN.md` section 7) | Cosine numbers, CPU timer, phone recording, precision side by side |

### 7.3 Running log of errors and surprises
Besides the planned reels, add an entry to the "Errors and surprises" section of `REEL_LOG.md` whenever something
is worth telling: a parity mismatch and its cause (e.g. round-half-to-even), a platform-only failure (FMA on arm64,
Windows file locks), a check that found a real bug. Keep each entry to 3 lines plus the path of the raw log.

---

## 8. Risks and what to do

| Risk | Sign | Action |
|---|---|---|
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
