# C++ port: status log of P0 to Gate P7 (archive)

_Moved out of `STATUS.md` by CL1 (2026-12-30): one section per finished step, gate review, speed step and the old "State"
list, in their old order and unchanged. Nothing here binds a later step; what does is in `STATUS.md` ("Decisions",
"Open items") and the PLAN.md Status table. Gate P8 (2026-12-31) moved the Gate P7 review and the sections of CL1,
P8.1 and P8.2 here, unchanged, at the end of this part; Gate P9 (2027-01-01) the Gate P8 review and the sections of
P9.1, P9.2, the dependency bump, P9.3 and P9.2c, after them; Gate P10 (2027-01-02) the Gate P9 review and the
P10 Finish section (with P10.1), after those._

## Gate P0 review (2026-12-05, Opus 5.5): PASSED
- `main` at `8825762` (P0.7, #27); CI on `main` green (user's report).
- Checks bite (table below): sufficient. Unused variable and narrowing fail gcc, clang and tidy;
  6 parameters fails tidy (`readability-function-size`, threshold 5), as expected not the compilers. Ran with
  clang-tidy 18.1.3, not the pinned 23.1.6: accepted, same `.clang-tidy` (`WarningsAsErrors: '*'`) and the checks
  exist in both. MSVC not planted (the plan does not ask for it).
- ARCHITECTURE.md pinned versions match the repo: googletest submodule = tag v1.18.0, cgltf = tag v1.15,
  clang-format 23.1.5 / clang-tidy 23.1.6 / gersemi 0.29.2 in `requirements-dev.in`, NDK 30.0.16248370, Xcode 26.6,
  iOS 16.3, API 28, CMake 3.28, presets schema 6.
- Known limits carried forward: macOS arm64 only compiled (universal build), not tested, until `macos-latest` is back
  (gate P8); Android arm64 and iOS device build only; no MSVC planted-warning run.

### Checks bite (run 2026-12-05)
Run in a cloud session (Sonnet 5.5, the user's go) on a throw-away clone of `main` `8825762`; nothing committed.
Tools: g++ 13.3.0, clang++ 18.1.3, clang-tidy 18.1.3 (CI pins clang-tidy 23.1.6: not run with the planted code).

| Planted in `cpp/src/core/consts.cpp` | linux-gcc build | linux-clang build | linux-tidy |
|---|---|---|---|
| unused variable | fails (`-Wunused-variable`) | fails | fails |
| narrowing `double` -> `int` | fails (`-Wfloat-conversion`) | fails | fails (`narrowing-conversions`) |
| function with 6 parameters | passes (not a compiler warning, expected) | passes | fails (`readability-function-size`: 6 parameters, threshold 5) |

`check_source_rules.py` does not check parameter counts (passes in all three). Without the planted code all builds and
the source rules pass. Raw log (user's PC, git-ignored): `private/reel_material/R2/p0_checks_bite.log`.

## Gate P1 review (2026-12-06, Opus 5.5): PASSED
- `main` at `80ffa5d` (P1.3, #34); CI on `main` green (user's report).
- Gate claim shown in the cloud (linux-gcc, 88/88 tests): a throw-away program read `build_model.json` of robot, frog
  and bear into the C++ `LegoModel` and wrote the model files with `model_to_json_text`; `compare_builds.py` gave the
  golden fingerprint and inventory for all three (exit 0). The C++ files are byte for byte what `model_json.py` writes.
- Checks bite: planted changes in the robot file (colour, h_plates, notch, one grid cell, base_layers, one piece fewer)
  all exit 1. Not detected, by design: piece order (fingerprint sorts pieces). No golden case has accents (all three
  have none, base colour 3, front "-y"): accents are pinned only by `model_json_example.json`. `base_margin` is not in
  the fingerprint (Python's choice); the C++ round-trip test covers it.
- Submodules are the pinned tags: json v3.12.0 (`55f9368`), cgltf v1.15 (`360db1a`), googletest v1.18.0 (`063de7e`).
- PLAN.md, ARCHITECTURE.md and REEL_LOG.md on the PC = `main`; ARCHITECTURE "Model file" matches `model.hpp` /
  `model_json`. Gate P1 row added to the Status table (docs-only PR).
- Findings, settled with the user (2026-12-06), written into PLAN.md in the gate PR:
  1. The C++ -> file -> `compare_builds.py` chain was not in CI. New step **P1.4 (Sonnet)**: `make_stage_fixtures.py`
     also writes `parity_data/<case>/build_model.model.json` (Python `model_json.py`), and a C++ parity test compares
     `model_to_json_text` of each golden final model with it byte for byte, on all five platforms.
  2. `cpp/tools/parity/report.py` (PLAN 4.2.1) goes into P2.1; the cross-platform canonical fingerprint test (4.1
     level 3, picosha2, `cpp/tests/golden/`) into P8.2.
  3. Accents gap noted in PLAN 4.1 (no golden case has accents; the example file pins them).

## P1.4 golden model files (2026-12-06, Sonnet 5.5): done, merged (PR of `cpp/gate-p1`, `main` `21a4aab`)
- Branch `cpp/gate-p1` (same PR as the Gate P1 docs). `make_stage_fixtures.py` writes
  `cpp/tests/parity_data/<case>/build_model.model.json` (final model of the stage `build_model`, `model_json.py`);
  helpers `load_final_model` / `write_final_model_file` in `cpp/tools/parity/stage_model.py` (LF line ends forced).
  `--check` compares every `.json` / `.bin` file, so it covers the new file; new Python tests for the file and for
  stale / missing / CRLF files.
- C++: `ModelFixture.EveryGoldenModelIsWrittenAsTheModelFilePythonWrote` (`model_fixture_test.cpp`) compares
  `model_to_json_text` of robot, frog, bear with the file byte for byte (binary read). `fixture_data_test.cpp` skips
  `*.model.json` when it lists stage files (the first run failed on that: the file has no `inputs`).
- `.gitattributes` is `* text=auto eol=lf`: LF on every checkout; trailing-whitespace / end-of-file-fixer leave the
  files unchanged (checked). Android runner pushes the whole folder `parity_data` (unchanged, test still glob-checks
  `*/*.json`).
- The three files were first generated in the cloud from `build_model.json` (no trimesh). Windows (user): the real
  re-record gave identical files (`git status`: only the three new files), `--check` up to date, Python tests 14/14
  and 16/16, windows-msvc Release and Debug 89/89, run_all without failures in the part pasted (the end of the
  output was cut off). Cloud: gcc / clang Release + Debug, tidy 18.1.3, sanitize (GCC): 89/89; a changed value, CRLF
  and an extra final newline make the new test fail. CI (all platforms, clang-tidy 23): green (user's report).
- Found a GCC 13 `null-dereference` trap (CHECK_LESSONS.md).

## P2.1 options + report.py (2026-12-06, Sonnet 5.5): done, merged (#36, `main` `424aab4`)
- Branch `cpp/p2-1-options`. One commit, one PR; CI green (user's report), Windows tests 101/101.
- `cpp/include/itb/core/options.hpp` (header only): `VoxelOptions`, `ColourOptions`, `ShapeOptions`, `PackingOptions`,
  `RepairOptions`, `BaseOptions`, `OutputOptions`, `BuildOptions` and the records they hold (`Box` of `CellRange`,
  `AccentOption`, `Paint`, `BaseZone`, `FrontOval`, `LayoutPiece`, `LayeredBaseOptions`, `PlateSize`, `ColourAlias`);
  Python names and defaults; 25 named `DEFAULT_...` constants.
- `cpp/tools/parity/option_defaults.py` writes `cpp/tests/parity_data/option_defaults.json` (`build_options` =
  `BuildOptions()`, `layered_base_options` = `LayeredBaseOptions(hidden_layers=0)`); `make_stage_fixtures.py` records it,
  so `--check` finds it stale. Python test `tests/test_cpp_option_defaults.py` (8).
- C++ (tests only): `tests/parity/options_json.*` (one field list per struct reads and writes the Python JSON form;
  `count_differing_values`), `metric.*` (metric line). Tests: `OptionDefaults.EveryDefaultIsTheValuePythonHas`
  (values differing, tolerance 0; three planted wrong defaults gave 3), `ReadingThePythonDefaultsGivesTheStructDefaults`,
  `ADefaultThatDiffersIsCounted`, `OptionsFixture.TheRobotOptionsAreTheDefaultsPlusTheCasesOwnSettings` (the 23 settings
  of the robot command line are written out in the test), robot / frog / bear options read and written back unchanged,
  frog layered base, frog alias, bear zone, `ParityMetric.*`.
- `cpp/tools/parity/report.py` + `tests/test_cpp_parity_report.py` (12); format in ARCHITECTURE.md "Parity metrics".
- clang-tidy traps found (optional access, test complexity, recursion, includes, reference members): CHECK_LESSONS.md.

## P2.2 stock loading (2026-12-06, Sonnet 5.5): done, merged (#37, `main` `520df92`)
- Branch `cpp/p2-2-stock` (from `main` `424aab4` = the merged P2.1, #36). Two commits (feature + CI fix), squash merge.
- Scope: the loading half of `Stock.from_csv` only (`itb/core/stock.hpp`, `src/core/stock.cpp`): `Stock` (`have`,
  `specials`, `l_have`), `load_stock_file` / `load_stock_text`, the two console lines as `StockLoading::notes`. The
  used-piece ledger and report come with P5 / P7; the `cli.load_stock` summary line with P8.1. No BuildOptions needed
  (`from_csv` takes no options). New: `csv_reader` (Python `csv.reader` excel rules), `ordered_counter.hpp`
  (`Counter` keeping first-added order; adding 0 lists the key).
- Parity: `StockFixture.*` loads `tests/fixtures/public/stock.csv`, compares all five ledgers in order with
  `load_stock.json` (robot, frog; bear has no stock): `PARITY|P2 stock|<case>|owned pieces of stock.csv|rows
  differing|0|0`; plus the notes line vs Python's printed text. `stock.csv` added to `TEST_DATA_FILE_NAMES` (Android).
- Checked against Python: throw-away fuzz (not committed), 6000 odd CSVs (quotes, CR/CRLF, BOM, blank lines, bad
  numbers, short rows): 0 differences in values, order, notes, height-error text. Planted defects (no L pieces,
  quantity + 1, no side swap) fail the tests; the fixture itself does not exercise side swap or colour case (unit
  tests do).
- Differences on input no real file has (ARCHITECTURE "Stock"): sizes beyond 32 bits, quantity >= 9e18, digit
  separators, non-ASCII spaces around a cell. Documented, no user decision needed.
- Cloud: linux-gcc / clang (Release + Debug), linux-tidy (18.1.3), linux-sanitize (GCC) 140/140; raw gcov: stock.cpp
  97 % lines, csv_reader.cpp 100 %; Android runner tests 10/10; source rules; ruff. Windows (user): windows-msvc
  Release + Debug 140/140, `report.py` 8 metrics all in tolerance, `make_stage_fixtures.py --check` up to date,
  Android runner tests 10/10. First CI run (clang-tidy 23, Doxygen) failed on two things, fixed in the second commit
  (CHECK_LESSONS.md: math parentheses, Doxygen `@return`).
- Size: about 365 lines of logic in `src` / `include` (531 counting includes, guards, braces); tests ~540 lines.
- The real Python `Stock.from_csv` runs in the cloud (no trimesh needed), good for fuzzing a C++ port against Python.

## P2.3a numeric replicas, part 1 (2026-12-06, Opus 5.5): done, merged (#38, `main` `58edafb`)
- User's decisions (2026-12-06): P2.3 split into four PRs: **P2.3a** `floor_div` / `floor_mod`, `pairwise_sum`,
  `unique` / counts + `bincount`, `convolve` + the seeded fixtures; **P2.3b** `label`, dilation / erosion,
  `binary_fill_holes`; **P2.3c** `distance_transform_edt` with indices; **P2.3d** `gaussian_filter`. The brick step never
  calls `gaussian_filter` (searched `image_to_bricks`): the user wants it implemented anyway.
- What the package really calls (for b-d): `label` 2D / 3D with the default, 2D cross, 2D ones, 3D face, 3D ones
  structures; `binary_dilation` iterations 1 (2D cross, 3D face, 3D ones); `binary_erosion` 2D cross and (1,3,3) cross,
  `border_value=0`, `iterations=max(1, shell)`; `binary_fill_holes` default structure, 2D (`pinholes`) and 3D (trimesh
  `VoxelGrid.fill()`, default method "holes" = `ndimage.binary_fill_holes`, checked in trimesh 5.2.2); EDT only 3D,
  `return_indices=True`, distances unused; `convolve` only int32 with `mode="constant"`, `cval=0`. `cKDTree` (P4) and
  `ConvexHull` (P6) are not part of P2.3.
- numpy facts (checked in numpy 2.2.6 source and by experiment): `np.sum` of float64 = identity 0.0 + pairwise sum (so
  all -0.0 sums to +0.0); the pairwise sum starts runs under 8 at -0.0, blocks of <= 128 use 8 partial sums
  `((r0+r1)+(r2+r3))+((r4+r5)+(r6+r7))`, then the rest; longer runs split at `n/2 - (n/2 % 8)`; no chunking at 8192.
  scipy `convolve` sums in double and casts to the output type.
- Branch `cpp/p2-3a-numeric` (from `main` `520df92` = P2.2 merged, #37). Module `itb::numeric` (`src/numeric`,
  `include/itb/numeric`), `itb::unravel_index` in `grid.hpp`. `numeric_fixtures.py` writes
  `parity_data/numeric/` (`RandomState(20261206)`, ints drawn as int64), called by `make_stage_fixtures.py`.
  `NumericFixture.PairwiseSumIsNumpysSumBitForBit`: 0 sums not bit-identical. Planted defects (block 256, no kernel
  flip, truncating division, -0.0 identity) fail. Python test `test_cpp_numeric_fixtures.py` 4/4.
- Cloud: linux-gcc / clang (Release + Debug), tidy 18.1.3, sanitize (GCC); raw gcov 100 % lines of the new
  .cpp files. The fixtures were generated in the cloud with numpy 2.5.3 (pin 2.2.6): `--check` on Windows confirms them.
- User's rule (2026-12-06, PLAN.md 5.1 "Standard library first"): use `std` before own code, no reinvented wheels. Own
  code only where `std` has nothing, or where a float result / an order depends on numpy's or scipy's algorithm. Only
  `pairwise_sum` really needed numpy's algorithm (one real use: `stability._centre_of_cells_mm`, z = (i + 0.5) * 3.2);
  `//` / `%`, unique, bincount, convolve, dilation / erosion and fill have integer results any correct code matches.
  Still exact copies: `label` numbering, EDT tie choice, `gaussian_filter`. User (2026-12-06): "we need math to be
  exact, not reimplement everything because we can": helpers are proven by unit tests only (no parity fixtures),
  `count_values` returns a `std::map`, `convolve` uses a list of weight taps; only `pairwise_sum` has a fixture.
- Windows `--check` found two traps (REEL_LOG): (1) fixture inputs from `standard_normal` / `np.power` had other bits on
  Windows (platform log / exp) -> inputs now integer draws + `np.ldexp`; (2) the pinned numpy 2.2.6 sums in chunks of
  8192 values (NPY_BUFSIZE), the cloud's numpy 2.5.3 does not -> `pairwise_sum` chunks like 2.2; the committed sums are
  the ones 2.2.6 wrote on Windows. The numpy upgrade must re-record and adapt `pairwise_sum` (PLAN 4.3).
- CI (clang-tidy 23) needed a second commit (`reserve`, CHECK_LESSONS.md).

## P2.3b label / morphology / fill (2026-12-07, Opus 5.5): done, merged (#39, `main` `f936c67`)
- Branch `cpp/p2-3b-label-morphology` (from `main` `58edafb`). One commit, CI green on the first run (user's report,
  2026-12-07); the merged files are exactly the ones written from the cloud (pre-commit changed nothing).
- Calls re-checked with grep (same list as in P2.3a above). Cloud scipy is 1.18.1 = the pin (numpy 2.5.3 is not).
- `itb::numeric`: `Structure` (`structure.hpp`: odd sizes, cells symmetric about the centre as scipy's label demands;
  `offsets()`; makers `cross_structure_2d`, `square_structure_2d` (one layer), `face_structure_3d`, `cube_structure_3d`;
  `offset_cell`). `label` (`label.hpp`): scan in C order, flood each new region with a list of cells to visit (no
  recursion); this gives scipy's numbers, which are the order of each region's first cell (checked in Python against
  scipy before writing C++). `morphology.hpp`: `binary_dilation` / `binary_erosion` (border 0, iterations >= 1, 0 is an
  error) as any_of / all_of over the structure offsets; `binary_fill_holes` = mask + regions of the outside of the mask
  (found with `label`) that do not reach the grid border. 2D = grids of one layer with a one-layer structure.
  `itb::ravel_index` in `grid.hpp`; the fixture reader reads int32 now (P2.3a had not added it).
- Rule 5.1: morphology and fill proven by unit tests only; `label` also by `parity_data/numeric/label.json` (36 masks:
  6 per package call, integer draws only, 2D up to 32 x 32, 3D up to 12^3, density 5-85 %; ~57 KB).
  `NumericFixture.LabelNumbersTheRegionsAsScipyDoes`: `PARITY|P2 numeric|-|label of seeded random masks (2D and 3D,
  every structure the package passes)|elements differing|0|0`. Planted defect (scan in reverse C order): 2478 and two
  unit tests fail. Throw-away fuzz of 4000 random masks against scipy 1.18.1 (label, dilation, erosion with iterations
  1-3 incl. the (1, 3, 3) cross on 3D, fill with all four structures): 0 differences.
- Cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (18.1.3), linux-sanitize (GCC) 203/203; raw gcov lines
  label 94 %, morphology 96 %, structure 98 % (the rest are throws); source rules; ruff; mypy. Avoiding the known
  clang-tidy 23 traps from the start worked: no CI fix commit (new ones found: CHECK_LESSONS.md).
- Size: ~520 raw lines in `include` / `src` / the fixture tool (with Doxygen), about 250 of logic; tests ~400.

## P2.3c distance_transform_edt indices (2026-12-07, Opus 5.5): done, merged (#40, `main` `6737b3e`)
- Branch `cpp/p2-3c-edt` (from `main` `f936c67`). 84 files written into the PC folder from the cloud (11 code / docs,
  73 fixture files), all re-staged and compared byte for byte. Windows (user): all checks passed (build, tests,
  `report.py`, `--check`, Python fixture test). One feature commit plus one empty commit to restart a stuck CI run
  (`git commit --allow-empty`); CI green, squash-merged.
- Calls re-checked with grep: two, `colour_sampling.fill_from_nearest` and `color_cleanup.nearest_fill`, both
  `distance_transform_edt(~mask, return_indices=True)` on 3D grids, distances dropped; no `sampling`, no other keyword;
  both return early when the source mask is empty.
- `itb::numeric::distance_transform_edt_indices` (`distance_transform.hpp/.cpp`, ~220 lines with Doxygen): returns
  `Grid3D<GridIndex>` (nearest cell outside the mask, per cell); `GridIndex` got `operator==`. Port of scipy 1.18.1
  `ni_morphology.c` `_ComputeFT` / `_VoronoiFT` without sampling. scipy's recursion over the axes is one pass along z,
  then y, then x over every line (each line reads and writes only its own cells), so plain loops. Float expressions in
  scipy's order. Ties: the candidate test pops only on > 0, the walk moves on only when the next candidate is strictly
  nearer, so on a tie the earlier one stays. Across axes that is NOT the first cell in C order (unit test: in
  `#. / .#` cell [0,0,0] gets [0,1,0], not [0,0,1]). A mask with no cell outside it is an `itb::Error` (scipy returns
  -1; the package never calls it so). Exact while every axis has < 2^17 cells.
- Found: popping on an exact 0 in the candidate test (`>=` instead of `>`) gives the same result (fuzz of 4000 masks):
  the three candidates are then equally near at one point and the walk keeps the earliest. Code keeps scipy's form.
- Fixture `parity_data/numeric/distance_transform_edt.json` (36 3D masks, integer draws: 12 up to 5^3, 12 up to 12^3,
  12 mirrored along every axis; densities 5-97 %, at least one cell outside; 1771 of 3486 mask cells have 2+ equally
  near cells). Size: about 85 KB of data in 73 files. The user asked whether that is too much data: no (parity_data is
  ~8.3 MB, mostly meshes); the medium masks are ~60 % of it. Only the new files were copied from the cloud.
- Parity `NumericFixture.DistanceTransformEdtChoosesTheNearestCellsScipyChooses`: `elements differing` 0 (elements
  of the indices arrays). Planted defect (on a tie take the later candidate): 3050 and three unit tests fail.
- Throw-away fuzz against scipy 1.18.1: final code 6012 masks (~3.2 M cells, incl. 12 of 30-60 cells per axis), earlier
  drafts 11 000 more: 0 differences.
- Distances: no metric (proposed to the user, no objection): numpy computes them from the indices (sqrt of integer
  sums, correctly rounded), so equal indices give equal distances, and on a tie both choices have the same distance.
  PLAN 4.2.1 row now says "EDT indices (the distances are unused, not compared)".
- Cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (18.1.3), linux-sanitize (GCC) 212/212; raw gcov lines
  distance_transform 97 %; source rules; ruff; Python test 5/6 in the cloud (the failing one is the known stale
  `pairwise_sum` of numpy 2.5.3); mypy: one error in `palette_matching.py` from the cloud's OpenCV stubs, same on
  `main`. CI (clang-tidy 23): green on the first run.

## P2.3d gaussian_filter (2026-12-08, Opus 5.5): done, merged (#42, `main` `93c3a04`)
- From `main` `768fc52` (#41 module diagram, after P2.3c #40). grep: no `gaussian` call in `image_to_bricks` outside
  `images_to_model` (implemented anyway, user's decision 2026-12-06).
- Scope (user's yes 2026-12-08): float64 only, 2D (grid of one layer, sigma 0 along z) and 3D, one sigma per axis,
  order 0, modes reflect / constant / nearest / mirror / wrap, cval, truncate, radius. Not: orders 1-3, `output=`,
  `axes=`, a mode / radius per axis.
- exp risk (checked before any C++): numpy 2.2.6 on Windows uses the UCRT `exp` (its AVX512F path is compiled out under
  `_MSC_VER`, SVML only on Linux x86-64); the UCRT has an FMA3 and a non-FMA3 `exp`. Cloud, 22 857 kernel arguments of 560
  sigmas vs a correctly rounded exp (`decimal`, 60 digits): glibc 2.39 misses 11, numpy 2.5.3 (SVML) 1036; one miss
  changes every weight. **User's decision (2026-12-08): `std::exp` + accepted deviation D1** (new file
  `docs/cpp_port/DEVIATIONS.md`): max abs error <= 1e-12, `elements not bit-identical` printed as info. Proposed and not
  taken: own correctly rounded exp (CORE-MATH port), weights from the caller.
- `itb::numeric::gaussian_filter` / `gaussian_radius` / `gaussian_kernel`, `GaussianFilterOptions`, `BoundaryMode`
  (`gaussian_filter.hpp/.cpp`, ~290 raw lines with Doxygen): port of `_gaussian_kernel1d` (sum = `pairwise_sum`),
  `gaussian_filter1d`, `gaussian_filter` (z, y, x passes, sigma <= 1e-15 skipped), the symmetric branch of
  `NI_Correlate1D` (centre * w0, then (l + r) * w[-d] from the outermost pair inwards) and `NI_ExtendLine`.
- Fixture `parity_data/numeric/gaussian_filter.json` (33 calls, values < 64 so 1e-12 means something: the error is about
  5e-15 of the largest input). The outputs depend on numpy's exp, so the Windows PC re-recorded them (10 of 33 calls
  differ from the cloud's; 66 files, 79 836 bytes). Parity `NumericFixture.GaussianFilterIsWithin1e12OfScipy` against the
  Windows recording: cloud 7.1e-15, 84 of 4120 not bit-identical. Planted defect (reflect extended as mirror): error
  21.4. Fuzz of the final code, 9000 calls (~2.56 M elements) against scipy run with the same `exp` (glibc): 0 not
  bit-identical. The tolerance does not see a changed order of additions; the fuzz did.
- Cloud: gcc / clang Release + Debug, tidy 18.1.3, sanitize (GCC), coverage 227/227; raw gcov 99 % lines; source rules,
  ruff, mypy; Python test + 1 (cloud 6/7: the known stale `pairwise_sum`).
- The first Windows build (MSVC) and the first CI run (clang-tidy 23) each failed on a `std::array` iterator trap
  (CHECK_LESSONS.md). `make_stage_fixtures.py --check` failed in CI: CI's Linux numpy recorded 5 gaussian outputs with
  other last bits. User's choice (2026-12-08): `--check` compares `numeric/gaussian_filter.output.*.bin` within 1e-12
  (`fixture_compare.py`, `FLOAT64_TOLERANCE_BY_NAME_PREFIX`), everything else byte for byte. The edge case "single cell,
  mirror" became a 1 x 3 x 1 line (a single cell's output equalled its input bit for bit in the cloud only, so the
  encoder stored it once there and the JSON differed).
- Docs: Status row P2.3d, PLAN 4.2.1 row (gaussian 1e-12, pairwise_sum stays 0), Gate P2 note, ARCHITECTURE (diagram
  box, Modules table, Numeric replicas table + fixture), REEL_LOG entry, DEVIATIONS.md D1.

## P2.4 random replicas (2026-12-08 .. 12, Opus 5.5): done, merged (#43, CI green 2026-12-12)
- Branch `cpp/p2-4-random` (from `main` `93c3a04`). Three commits: feature, trailing comma, `std::ranges::upper_bound`
  (both clang-tidy 23, CHECK_LESSONS.md); vulture failed in pre-commit before the first commit (two unused attributes,
  fixed before committing).
- Call sites (grep of `image_to_bricks` without `images_to_model`): only two. `base/stand.py`:
  `np.random.RandomState(zone_seed).uniform(0, 2 * np.pi, 4)` per base zone, one stream. `packing/joint_retile.py`:
  `random.Random(7).choices(opts, weights=[(w * d) ** 1.5 ...])[0]` per uncovered cell of a random draw (one `random()`
  each, also for a single option); areas <= 30 (`RETILE_MAX_CELLS`). OpenCV's RNG is P4.2.
- Sources read (sparse clones): numpy v2.2.6 `random/` (`_mt19937.pyx` `_legacy_seeding`, `mt19937.c/h`, `mtrand.pyx`
  `uniform`, `_common.pyx` `cont`, `distributions.c` `random_uniform`), CPython v3.12.16 `_randommodule.c`
  (`random_seed`, `init_by_array`, `genrand_res53`) and `random.py` `choices`.
- Facts: numpy's integer seeding (`mt19937_seed`) = init_genrand = the constructor `std::mt19937(seed)`, so no own code;
  numpy accepts seeds 0 .. 2^32 - 1. CPython seeds `init_by_array` of the 32-bit words of abs(seed) (`std::seed_seq` is
  different). Both make doubles as `(a >> 5) * 2^26 + (b >> 6)) / 2^53` (exact). numpy uniform: `range = high - low`
  once, then `low + range * x` per draw. `choices`: `itertools.accumulate` left to right, `total = cum[-1] + 0.0`,
  `bisect_right(cum, random() * total, 0, n - 1)`. Python's `int ** 1.5` calls the platform's C `pow`: glibc is
  correctly rounded for areas 1 .. 1334 (first miss 1335; 157 misses in 1 .. 200 000), so `sqrt(area^3)` (exact cube,
  IEEE sqrt) equals it for the areas used.
- Code (`include/itb/numeric/random/`, `src/numeric/random/`): `random_double_53bit`, `LegacyRandomState` (seed
  `std::uint32_t`, `uniform(UniformBounds, count)`), `PythonRandom` (seed `std::uint64_t` = abs(seed), `random()`,
  `choices(weights)` -> index; CPython's `init_by_array` state handed to `std::mt19937::seed` through a seed-sequence
  class that copies the 624 words), and `power_three_halves` (`include/itb/numeric/`). No standard distribution, no
  `std::rand`, no `std::seed_seq`.
- Fixture `parity_data/random/` (`random_fixtures.py`, ~460 KB in 29 files; exact on every platform): numpy seeds 1 and
  2^32 - 1 with 10 000 draws (seed 1 first as stand.py draws 3 zones), 0, 7, 2^31, 12345 (other bounds) with 100;
  CPython seeds 7 and 2^40 + 3 with 10 000 `random()` + 10 000 `choices` (64 weight lists of area ** 1.5), 0, -7,
  2^32 - 1, 2^32, 2^64 - 1 with 100; `area ** 1.5` for 1 .. 30. Parity `RandomFixture.*`: draws differing 0 (three
  metrics), `area ** 1.5` values not bit-identical 0. `tests/test_cpp_random_fixtures.py` (6) also checks that Python's
  `area ** 1.5` is correctly rounded for 1 .. 30 on every platform of the Python CI.
- Planted defects: init_by_array without `+ j` (10 200 / 7591 draws differing), a shift of 6 instead of 5 (20 500),
  `a * sqrt(a)` (8 of 30 values), `lower_bound` (unit test). Not seen by any test: dropping CPython's `hi = n - 1` limit
  in `choices` (it matters only when `random() * total` rounds up to the total; no real draw does); kept as CPython has
  it.
- Refactors in the same PR: `count_not_bit_identical` moved to `tests/parity/metric.hpp`; `read_stage_record` /
  `read_fixture_array` in `stage_encoding.py` (used by both fixture tests); `write_seeded_fixture_files` in
  `numeric_fixtures.py` (used by both fixture tools).
- Cloud: linux-gcc / linux-clang (Release + Debug), linux-tidy (18.1.3), linux-sanitize (GCC), linux-coverage 253/253;
  raw gcov lines of the new files 91-100 %; vulture 2.16 (from a clone of its tag), ruff, mypy. libc++ and MSVC accept
  the seed sequence (CI green).

## P2.5a OpenCV RGB->Lab float (2026-12-12, Opus 5.5): done, merged (#47, `main` `04789c1`)
- Branch `cpp/p2-5a-lab-float` (from `main` `6208eaa`). Model rule PLAN 2.6: P2.5 is Opus; this session is Opus 5.5.
- Call sites (grep of `image_to_bricks` without `images_to_model`): `palette_matching.rgb_to_lab` (float32
  `rgb / 255.0`, `COLOR_RGB2LAB`; inputs: whole 0 .. 255 values from surface colours, palette and single cells; half
  steps from `np.median` in `cluster_to_lego`; any float32 from region means with `--color-groups 0`),
  `palette_matching.enhance_colors` (`COLOR_LAB2RGB` of float32 after `100 * (clip(L, 0, 100) / 100) ** 0.85` and
  a, b * 1.3; then `* 255 + 0.5`, clip, uint8), `surface_cleanup.denoise_voxel_colors` (uint8 `COLOR_RGB2LAB`;
  `USE_DENOISE = False`). All three pass `reshape(-1, 1, 3)`.
- Sources read: OpenCV tag 5.1.0 (opencv-python tag 95 points at it): `imgproc/src/color_lab.cpp`, `color.hpp`,
  `core/src/softfloat.cpp`, `hal/ipp/src/color_ipp.cpp` (`IPP_DISABLE_RGB_LAB 1`, and only for non-sRGB),
  `cmake/OpenCVCompilerOptimizations.cmake` (x86-64 baseline SSE3, `color_lab.cpp` not dispatched; SSE `v_fma` is
  mul + add); KleidiCV and carotene have no Lab. The cloud's OpenCV is 5.0.0: its Lab and softfloat code differs from
  5.1.0 only by refactoring.
- Facts: images one pixel wide always take OpenCV's scalar loop; for float Lab->RGB the SIMD loop gives other bits
  (138 068 of 200 000 pixels, up to 7.9e-6), for both RGB->Lab paths not. Float RGB->Lab (sRGB) is fixed point:
  clip, `cvRound(v * 2^14)`, trilinear interpolation in the int16 table of 33^3 points (blue first) with weights in
  1/16. OpenCV's `cbrt` cuts the mantissa (cbrt(-27) = -2.9999998). Around the calls: numpy float32 `** 0.85` in
  `enhance_colors` is platform-dependent (cloud numpy 2.5.3 with SVML: 3184 of 16 331 L values miss the correctly
  rounded result; `double` pow rounded to float: 0); P4.2.
- Code (`include/itb/numeric/colour/`, `src/numeric/colour/`): `opencv_soft_math` (`opencv_cube_root`,
  `opencv_power` with OpenCV's `exp` / `log` and their tables: 64 + 512 constants), `opencv_lab_tables`
  (`opencv_srgb_to_linear`, `build_rgb_to_lab_table`, `lab_table_place`), `opencv_lab` (`RgbFloat`, `LabFloat`,
  `OpenCvLabConverter::rgb_to_lab`). Checked bit for bit against OpenCV's `softfloat.cpp` built alone (cube roots of
  all floats in [2^-126, 2) and more ranges, 1.2 M powers) and against cv2 (all 2^24 colours, the 511^3 half steps,
  2.5 M random floats incl. NaN, inf and values outside 0 .. 1) before the tests existed.
- picosha2 v1.0.1 submodule (`cpp/third_party/picosha2`, target `itb::picosha2`, tests only); the fixture reader reads
  `float32`; THIRD_PARTY_NOTICES.md: picosha2 and the OpenCV port.
- Fixture `parity_data/colour/rgb_to_lab` (99 KB, 3 files; `colour_fixtures.py` through the package's `rgb_to_lab`):
  sha256 of the 256^3 whole-colour table and of 1 000 000 seeded half-step colours (seed 20261213), 4096 region-mean
  samples. Parity `ColourFixture.*` (3 tests): tables differing 0, sample sets differing 0, elements not
  bit-identical 0. The first version hashed the full 511^3 half-step table too: 13 s Release, 2 min 18 s gcc Debug,
  607 s MSVC Debug on the PC (all 275 tests passed there, Release and Debug); now 1.8 s Release, 17.6 s gcc Debug,
  74.6 s MSVC Debug on the PC (2026-12-13: whole-colour table 69.9 s, half steps 4.6 s, region means 0.1 s).
- CI (2026-12-13): clang-tidy 23 failed on `bugprone-signed-bitwise` (not in tidy 18) in `opencv_lab_tables.hpp`,
  `opencv_lab.cpp`, `opencv_soft_math.cpp`. Fixed: unsigned shifts for constants, `/` and `%` for the never-negative
  fixed-point values (new test: no table entry is negative), an exact floor split of OpenCV's signed exp steps; outputs
  unchanged (2.5 M random floats, the 511^3 half-step grid, 1.2 M powers against OpenCV's softfloat); 277/277.
- Planted defect: blue / red order of the additions of an XYZ row: the whole-colour table and the half-step samples
  differ, the 4096 region means do not (CHECK_LESSONS.md).
- Cloud: linux-gcc / linux-clang (Release + Debug) 274/274 (gcc Release 275/275 with the last-log-entry test), clang-tidy 18.1.3 on the new and changed files,
  linux-sanitize (GCC), linux-coverage 274/274 (raw gcov lines 97-100 %; the uncovered last-log-entry branch got a test
  afterwards), source rules, ruff, ruff format, mypy (only the known `palette_matching.py` stub error), vulture 2.16,
  `test_cpp_colour_fixtures.py` 5/5. PC (first version): windows-msvc Release + Debug all passed. Not run: macOS,
  Android, iOS, clang-tidy 23, gersemi, gcovr, Doxygen. PC 2026-12-13: `make_stage_fixtures.py --check` with the
  pinned opencv-python 5.1.0.95 up to date (the hashes recorded with the cloud's OpenCV 5.0.0 hold).

## P2.5b OpenCV Lab->RGB float and uint8 RGB->Lab (2026-12-13, Opus 5.5): done, merged (#48, `main` `7698991`, 2026-12-19)
- Branch `cpp/p2-5b-lab-inverse-bytes` (from `main` `04789c1`). Model rule PLAN 2.6: P2.5 is Opus; this session is Opus
  5.5. Scope agreed with the user 2026-12-13 (as proposed, short version).
- Call sites: `enhance_colors`: `cv2.cvtColor(lab.reshape(-1, 1, 3).astype(float32), COLOR_LAB2RGB)` after
  `rgb_to_lab`, the float32 `** 0.85` of L (P4.2) and `lab[:, 1:] *= 1.3` (numpy 2: float32 times float32(1.3), not in
  double; checked); after it `* 255 + 0.5`, clip, uint8 (P4). `denoise_voxel_colors`: uint8
  `cvtColor(current.reshape(-1, 1, 3), COLOR_RGB2LAB)`, then float32 and `np.hypot(a - 128, b - 128)` (the platform's
  `hypotf`: check the 256^2 integer pairs on the PC when P4 ports it).
- Sources: OpenCV tag 5.1.0 (sparse clone) `color_lab.cpp`: `Lab2RGBfloat` (scalar loop), `splineBuild`,
  `splineInterpolate`, `applyInvGamma`, `createLabTabs` (`sRGBInvGammaTab`, `sRGBGammaTab_b`, `LabCbrtTab_b`),
  `RGB2Lab_b`; the same text in 5.0.0 (the cloud's cv2). Shape: float Lab->RGB one pixel per row and wide rows differ on
  9 265 916 of the 2^24 boosted colours (scalar loop ported); uint8 RGB->Lab gives the same bytes for both shapes.
- E0, no deviation: before any test, the C++ code gave cv2's bits on all 2^24 boosted colours, 2 000 000 random Lab
  colours (L -20 .. 120, a, b -200 .. 200) and edge values (Lab->RGB), and all 2^24 colours (uint8), at the first try.
- Code: `opencv_spline` (`build_cubic_spline`, `interpolate_cubic_spline`), `opencv_colour_constants.hpp` (D65 and both
  matrices, moved out of `opencv_lab_tables.cpp`), `opencv_lab_tables` + `opencv_linear_to_srgb`,
  `build_linear_to_srgb_spline`, `build_srgb_to_linear_byte_table`, `build_lab_cube_root_byte_table`,
  `build_rgb_to_xyz_byte_coefficients`; `OpenCvLabConverter::lab_to_rgb`; `opencv_lab_bytes` (`RgbByte`, `LabByte`,
  `OpenCvByteLabConverter`). `CV_DESCALE` as `floor_div` (no signed `>>`). THIRD_PARTY_NOTICES.md: the ported parts.
- Fixtures (`colour_fixtures.py`): `lab_to_rgb` (sha256 of the boosted whole-colour table, sha256 of 1 000 000 drawn
  Lab colours, seed 20261214, 360 edge colours with their RGB; 9 KB) and `rgb_to_lab_bytes` (sha256 of all 2^24 uint8
  colours); `rgb_to_lab` unchanged. Written in the cloud with OpenCV 5.0.0 (same Lab code): the user runs `--check`
  with the pinned 5.1.0.95 on the PC.
- Tests: parity `ColourFixture.*` 4 new (tables differing 0, sample sets differing 0, elements not bit-identical 0,
  tables differing 0); unit `CubicSpline.*` 6, `OpenCvLinearToSrgb.*` 2, `LinearToSrgbSpline.*` 1, `OpenCvLabToRgb.*`
  4, byte tables and converter 5; Python `test_cpp_colour_fixtures.py` 11/11 (cv2 directly on every table and sample
  set, and `mock.patch.object(cv2, "cvtColor", wraps=...)` checks that the package calls OpenCV with the tool's shape).
- Test expected values changed: one. `OpenCvLabToRgb.TakesThePrimariesBack`, red of the blue primary,
  `0.00011212243F` (8 digits, named the neighbouring float) -> `0.000112122434F`, from cv2's value
  0.00011212243407499045. No code changed for a test.
- Rule added (user, 2026-12-19): a failing test means fix the code; expected values only from the reference (PLAN 2.2,
  `docs/CLEAN_CODE_SKILL.md` section 6).
- Planted defects: spline `b` with the c terms swapped (3 parity + 6 unit tests fail); matrix row added right to left
  (3 parity + 3 unit); one cube-root byte entry + 1 (only the full uint8 table); `L <= 8` as `L < 8` (only the edge
  grid); the tool's Lab->RGB reshaped `(1, -1, 3)` (5 Python tests), its uint8 call reshaped (only the call-shape test).
- Debug time (cloud, gcc Debug): colour tests 55 s (RGB->Lab table 20.6 s, Lab->RGB table 23.6 s, uint8 table 7.8 s,
  the rest 3 s); Release 5 s. MSVC Debug estimated from P2.5a's ratio: about 190 s for all seven colour tests (user
  times it on the PC).
- Cloud: linux-gcc / linux-clang (Release + Debug) 299/299, linux-sanitize (GCC) 299/299, linux-coverage 299/299 (raw
  gcov lines: opencv_spline 98 %, opencv_lab_bytes 100 %, opencv_lab 100 %, opencv_lab_tables 96 %), clang-tidy 18.1.3
  on every new and changed file, clang-format 18, source rules, ruff, ruff format, mypy (only the known
  `palette_matching.py` stub error), vulture 2.16. Not run: Windows, macOS, Android, iOS, clang-tidy 23, gersemi, gcovr,
  Doxygen, `make_stage_fixtures.py --check` (no trimesh in the cloud), the full Python suite.
- CI (2026-12-19, #48 and the push to `main`, run 50527963528): every job green, so also Windows, macOS, Android, iOS,
  clang-tidy 23, gersemi, gcovr, Doxygen and `--check` with the pinned opencv-python 5.1.0.95 (the hashes recorded with
  OpenCV 5.0.0 hold). Whole `ctest` runs in that run (unit + parity tests): windows-msvc Release 18 s, Debug 3 min 3 s
  (the estimate was about 190 s for the colour tests alone); macos (x86_64) 8 s / 1 min 34 s; linux-gcc 5 s / 45 s;
  linux-clang 6 s / 38 s, on arm64 7 s / 1 min 15 s; the Android emulator step (boot included) 1 min 26 s; the iOS simulator step 5 min 55 s (the slowest test run; job
  limit 45 min).

## Gate P2 review (2026-12-19, Opus 5.5): PASSED
- `main` at `7698991` (P2.5b, #48); CI on `main` green (run 50527963528, read from the GitHub API: every job success,
  `cpp-passed` success; the last job, ios-simulator, ended 19:22 UTC).
- What CI runs (read from the workflows): both test programs (`itb_unit_tests`, `itb_parity_tests`) on Windows x64
  (MSVC, Release + Debug), Linux x86_64 (gcc and clang Release + Debug, plus tidy, sanitize, coverage) and arm64 (clang
  Release + Debug), macOS x86_64 (the x86_64 half of the universal build, Release + Debug), the Android x86_64 emulator
  (API 28) and the iOS x86_64 simulator (Release). Compiled only: macOS arm64, Android arm64, iOS device. `--check` runs
  on Linux only (`cpp_parity.yml`).
- Every P2 replica E0 against its fixtures on all five platforms: options, stock, `pairwise_sum`, `label`, EDT indices,
  the random replicas, `area ** 1.5` and the seven colour checks all have tolerance 0; `gaussian_filter` max abs error
  <= 1e-12 (D1). Every metric line has a matching `EXPECT`, so a green run means every metric within its tolerance.
  The integer helpers (`//`, `%`, unique, bincount, convolve, morphology, fill) are proven by unit tests only (PLAN 5.1,
  the user's decision), which also run everywhere.
- report.py on a linux-gcc run (cloud, after the fixes below): 24 metrics, 23 ok, 1 info (options 5, stock 3, numeric
  5 of which gaussian has 2, random 4, colour 7); gaussian max abs error 7.1e-15, 83 elements not bit-identical (glibc).
- Pins match the repo: submodules picosha2 v1.0.1 (`161cb3f`), googletest v1.18.0 (`063de7e`), json v3.12.0
  (`55f9368`), cgltf v1.15 (`360db1a`); numpy 2.2.6, scipy 1.18.1, opencv-python 5.1.0.95 in `requirements.txt`. Every
  header of `include/itb/numeric` is in the module table of ARCHITECTURE.md.
- Findings, settled with the user (2026-12-19), fixed in the Gate P2 PR:
  1. The gaussian metric missed a NaN: `std::max(largest, std::abs(e - a))` skips a NaN difference, so C++ output with
     NaN passed the metric and the `EXPECT_LE` (shown by a planted NaN: old code passed, new code fails with `inf`). Now
     a NaN difference counts as infinite, and a call with another number of elements makes the metric `inf` too (it
     failed only a separate `EXPECT` before). Test code only; CHECK_LESSONS.md.
  2. CI never showed the metrics: `ctest` prints the output of failed tests only, no workflow ran `report.py`, and the
     Android / iOS logs carry timestamps that `report.py --log` does not read. Now every desktop test run and the
     Android / iOS runs write the report into the job summary; a run without any metric line fails that step (user's
     yes: in this PR, as P1.4 went into the Gate P1 PR).
  3. Docs: PLAN 4.2.1 rows (options, stock, pairwise metric name, the seven colour metrics), Status row, ARCHITECTURE
     (diagram: Linux arm64 and the gaussian exception; Platforms; test programs of Visual Studio in `Release/` /
     `Debug/`; CI report steps), this file's P2.4 / P2.5b headers and State.
  4. Reel R3: `ColourFixture.RgbToLabOfEveryWholeColourHasPythonsSha256` prints the C++ hash (`C++ sha256 of the
     RGB->Lab table: 816e0c9b...`), the same text the Python one-liner of REEL_LOG.md prints (user's yes: test-only).
- Moved to later steps (in PLAN.md): report.py does not know which metrics to expect (a filtered-out test that prints
  nothing still gives "all ok"; the new CI step only catches "no metric at all"): a list of expected metrics with
  P8.2. The stock loading note `PYTHON_NOTES_OF_STOCK_CSV` is copied from Python's output by hand, not recorded, so
  `--check` does not see a changed text: covered by the P8 log comparison. Apple and Android arm64 never run the tests:
  D1 (`std::exp` of Apple's libm and bionic on arm64) is unverified there until `macos-latest` returns (Gate P8) and a
  real phone runs them (P9.4).
- Progress (re-check promised after Gate P2): Part A about 23 % by planned effort (P0-P2, about 10 of about 44 days).
  P0 and P1 took 4 calendar days for about 7 planned; P2 took 13 calendar days (work on about 6 of them) for 3-4
  planned, because the exact numerics grew (P2.3 split in four, `gaussian_filter` added, P2.5 split in two, full-table
  and edge tests). P4 (k-means), P5 (packing) and P7 (PDF) are of the same kind, so 4-6 weeks for Part A is no longer
  realistic; a fairer guess is 2-3 more months at the current pace.

## P3.1a GLB loading (2026-12-20, Sonnet 5.5): done, merged (#57, `main` `b0056c7`, C++ CI run 50672731147)
- Scope agreed with the user: P3.1 split in P3.1a (the loader) and P3.1b (`rotate_mesh`, `scale_mesh`); JPEG textures
  rejected (stb's JPEG differs from Pillow by up to 3 levels, PNG matched); transforms in float64 without a deviation;
  stb_image pinned to one commit as an exception to the tag rule (it has no tags; alternatives were a tagged PNG
  decoder or textures in P4.1).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("What the loader copies from trimesh").
- Evidence (cloud, gcc): the three golden models and all 12 synthetic cases (`parity_data/mesh/`) are bit-identical to
  Python's output (cloud numpy 2.5.3). `parent_child` was 1 ulp off with a plain sum loop; numpy's BLAS fuses the
  products, so `std::fma` is used (CHECK_LESSONS.md).
- Not verified: numpy 2.2.6 on the PC (the committed fixtures come from there). If a case is not bit-identical on the
  PC, stop: the fix needs a deviation (user's yes, an Opus job).
- User actions: add the stb submodule and pin it; run `make_stage_fixtures.py` (new `parity_data/mesh/`), then
  `--check`; Windows build + tests, `report.py`, pre-commit.

## P3.1b rotate_mesh and scale_mesh (2026-12-20, Sonnet 5.5): done, merged (#58, `main` `3f41a8f`, C++ CI run 50678112166)
- Scope: `itb::mesh::rotate_mesh` (about the centroid, X then Y then Z) and `scale_mesh` (target studs, Z stretch,
  moved to the origin) from `image_to_bricks/mesh/loading.py`. What was built: see the PLAN.md Status row and
  ARCHITECTURE.md ("What rotate and scale copy from trimesh").
- Checks on the PC (`notes/cpp_port/rotate_check_windows.py`, results in `rotate_check_windows_result.txt`):
  `np.deg2rad(x) == x * (pi / 180)`; the PC's `np.sin` / `np.cos` equal Python's `math` (Windows UCRT); `np.dot` of the
  3x3 and the point is matched by exactly one fused order (second, first, third product); `np.average` is a sequential
  numerator over the pairwise `np.sum` of the weights.
- **Deviation D2 (user: "yes, option 1", 2026-12-20):** the library uses `std::sin` / `std::cos`, so a rotation by an
  angle that is not a multiple of 90 degrees can differ from numpy by at most 1 ulp of the sine / cosine (about 1e-14 mm
  in the vertices); tolerance 1e-9 mm, the PLAN 4.2.1 fallback. Multiples of 90 degrees are bit-identical everywhere.
  The DEVIATIONS.md entry D2 and the final PLAN 4.2.1 wording were written by Opus on 2026-12-21 (docs PR). Trig
  cases carry the `trig_` prefix (`fixture_compare.py` tolerances 1e-9 for `trig_` and `rotation_matrices.`).
- Validation added (the Python code has none; only invalid inputs change): `rotate_mesh` refuses a non-finite angle;
  `scale_mesh` refuses a target below 1 stud, a zero or non-finite horizontal extent and a mesh without triangles
  (`itb::Error`). No DEVIATIONS entry planned; the user decides.
- Evidence (cloud, gcc `-Werror`, cloud numpy 2.5.3 + trimesh 5.2.2 recording): golden rotate, scale and chain for robot,
  frog and bear, 11 `mesh_edits` cases and 48 rotation matrices bit-identical (max abs error 0); unit 312 and parity 73
  passed; pinned clang-tidy and clang-format (versions in `requirements-dev.in`) clean on every changed C++ file; ruff and
  mypy clean on the new Python. Planted defects caught: fused-order of the matrix product (two variants), sequential
  denominator, unweighted mean, wrong Z stretch, no translation, rotation order Z-Y-X, flipped skew sign.
- Lesson: a tolerance hides last-bit defects. The 1e-9 trig cases could not see the matrix product order, so the exact
  part is tested separately: `mesh_rotation/rotation_matrices.json` feeds numpy's recorded sines and cosines and is
  compared bit for bit (CHECK_LESSONS.md).
- Not verified: MSVC, macOS, Android, iOS, the real recording on numpy 2.2.6 (new folders `parity_data/mesh_edits/`
  and `parity_data/mesh_rotation/`), `test_cpp_mesh_edit_fixtures.py::test_committed_fixtures_are_what_the_tool_writes`
  fails until they are recorded. If a bit-identical case differs on the PC, stop: that needs a decision.
- Later cleanup: a few small helpers are repeated in the three new unit tests.
- User actions: the commands in the final message (record fixtures, `--check`, build and test, `report.py`, pre-commit,
  PR).

## P3.2a voxelising the surface (2026-12-21, Opus 5.5): done, merged (#60, `main` `5e9e3c5`, C++ CI run 50876844808)
- Model rule PLAN 2.6: P3.2 is Opus; this session is Opus 5.5. Scope agreed with the user (2026-12-21, "go" on the
  proposal): P3.2 split in P3.2a (trimesh's `voxelized(pitch).fill()`) and P3.2b (`downsample_voxels` with the thin
  rule, box and reconnect, `voxelize_mesh`, `voxels_to_lego_units`, `surface_mask`); `VoxelMatrix` keeps trimesh's
  [x, y, z] order; a core helper `clip_cell_range` for `--voxel-box` comes with P3.2b; checks for invalid inputs; the
  library prints no log lines (the CLI prints them in P8.1).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("What the voxeliser copies from trimesh").
- Findings: trimesh 5.2.2's `subdivide_to_size` is the shared-midpoint version (templates for 1, 2, 3 cut sides; the
  2-cut diagonal with `<=`; `ValueError` after 10 rounds). The order of its distinct edges follows numpy's row hashes;
  it changes only the numbers of the midpoints, so C++ sorts the edges and the parity test compares canonical triangles.
  Nothing calls a platform library: E0 everywhere, no deviation. The trimesh of `requirements.in` with numpy 2.2.6 in
  the cloud (Linux) gives exactly the fine matrices recorded on the PC for robot, frog and bear.
- Evidence (cloud, gcc `-Werror`): golden fine matrices and origins of robot, frog, bear and all 18 `voxels/` cases
  identical (88 metric lines, all 0); unit 333 + parity 76 passed; linux-sanitize (gcc) unit 333 + `VoxelFixture` 3/3;
  clang-tidy and clang-format of `requirements-dev.in` clean on every changed C++ file (clang compile database);
  source rules; ruff, ruff format, vulture clean; mypy: no finding in the new files; `test_cpp_voxel_fixtures.py` 6/6.
- Planted defects, each fails the parity test: `<` for the diagonal tie, `std::round` for `std::nearbyint`, the one-cut
  winding, fill with the cube structure, and `>=` for the edge limit; the last passed every case until the case
  `edge_exactly_half_pitch` was added (CHECK_LESSONS.md).
- Fixture cases chosen with trimesh first: a sliver needs 10 rounds with a 1000 mm side and 11 with 1300 mm (the
  diagonals of two-cut triangles take one more round than the long side alone).
- Not verified: MSVC, macOS, Android, iOS, the recording on the PC (`parity_data/voxels/` is the cloud's recording with
  the pinned numpy, scipy and trimesh; `--check` on the PC must find it current).
- User actions: the commands in the final message (record fixtures, `--check`, build and test, `report.py`, pre-commit,
  PR).

## P3.2b voxelising, part 2 (2026-12-21, Opus 5.5): done, merged (#61, `main` `e0a81d2`, C++ CI run 50892599722)
- Model rule PLAN 2.6: P3.2 is Opus; this session is Opus 5.5. P3.2a's CI run 50876844808 read from the GitHub API
  first: success. Scope agreed with the user (2026-12-21): all of P3.2b in one PR (about 2 200 changed lines, user's
  choice over a split in three), synthetic cases in the new folder `parity_data/voxel_grids/`, the library returns only
  the count that cannot be counted afterwards (fine cells of `voxelize_mesh`), checks for invalid inputs without a
  DEVIATIONS entry (they change only inputs Python crashes on or turns to garbage).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("What downsampling and hollowing copy from
  voxelize.py").
- Findings: only robot reconnects pieces (2 joins), none of the goldens has a size tie or a box. Three branches give
  the same grid either way, so no test can tell them apart: the path cell that is the reached target (already kept),
  and the early return for a thin threshold at or above the threshold without a box (the thin rule then adds nothing).
  Nothing calls a platform library: E0 everywhere, no deviation.
- Evidence (cloud, gcc and clang `-Werror`, Release + gcc Debug): golden `downsample_voxels`, `voxelize_mesh`,
  `voxels_to_lego_units`, `surface_mask` of robot, frog, bear and all 52 `voxel_grids/` cases identical (99 metric
  lines, all 0); unit 358 + parity 81 passed; linux-sanitize (gcc) the new unit tests and `VoxelGridFixture` passed;
  clang-tidy and clang-format of `requirements-dev.in` clean on every changed C++ file (clang compile database; the
  two findings of `fixture.hpp` linted alone are on `main` too); source rules; ruff, ruff format, mypy, vulture clean;
  `test_cpp_voxel_grid_fixtures.py` 9/9 with numpy, scipy and trimesh of `requirements.in`. Voxel parity tests take
  33 s in gcc Debug.
- Planted defects, each fails a parity test: `>` for the threshold, the thin threshold and the box threshold (each on
  its own), face instead of cube dilation, the size tie to the lower label, search steps 0/1 and 4/5 swapped, search
  from the region cells of the main piece only, path cells not kept, no `min` of the box threshold, the box axes
  swapped, no negative wrap of a slice bound, `std::round` for `std::nearbyint`, a 3D cross for the erosion, one
  erosion for every shell, the skin ignoring the grid border, the early return ignoring the box, a box without its own
  threshold used. Cases were chosen with Python mutants first (seeded reconnect grids 55 and 65 show the step order).
- Found on the way: `test_cpp_voxel_fixtures.py`, `test_cpp_colour_fixtures.py` and `test_cpp_mesh_edit_fixtures.py`
  have no `if __name__ == "__main__": support.run_tests(globals())`, so `tests/run_all.py` runs them as scripts that
  define tests and call none (they "pass" without running). Fixed in this PR (user's yes 2026-12-21): the block added to
  all three; in the cloud voxel 6/6, colour 11/11, mesh edits 5/5.
- Not verified: MSVC, macOS, Android, iOS, the recording on the PC (`parity_data/voxel_grids/` is the cloud's
  recording with the pinned numpy, scipy and trimesh; `--check` on the PC must find it current).
- User actions: the commands in the final message (record fixtures, `--check`, build and test, `report.py`, pre-commit,
  PR).

## P3.3 shape edits (2026-12-21, Opus 5.6): done, merged (#62, `main` `ddabf9e`, C++ CI run 51395558509)
- Model rule PLAN 2.6: P3.3 is Sonnet; the session ran Opus 5.6, stopped and asked; the user's override for this step
  (2026-12-21): "yes, go on opus". Scope agreed with the user (2026-12-21): `fix_gaps_and_pinholes` moves to P4.3 (it
  calls `open_gaps`, `fill_pinholes`, `join_corners` and `fill_from_nearest`, which are not ported yet); the printed
  lines and `format_box` come with P8.1; an oversized post is refused without a DEVIATIONS entry (Python crashes there);
  one PR, no split.
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("What the shape edits copy from Python").
- Findings: `thicken_thin` and `widen_joints` compare the layer range of their box as plain numbers (`-2:5` starts at
  layer 0, `0:-1` is empty), while their rows and columns and every other box are Python slices. The golden builds reach
  only `ground_overhangs`: on the robot the other fixes of `fix_gaps_and_pinholes` change no cell, so its recorded grid
  is `ground_overhangs(grid, 2, 3)` alone (63 cells). The only floats are the distances of `add_prop` (exact IEEE
  arithmetic, the same steps as numpy). E0 everywhere, no deviation.
- Branches no test can see: the order of the four side neighbours, the `inside_box` test of the joint cell (the part is
  inside already), the order of the parts of a layer (each reads and fills only its own cells), measuring gaps and
  columns in the original or the filled grid, `0 < gap`, and the upper bound test of `add_prop`.
- Evidence (cloud, gcc and clang `-Werror`, Release): all 77 `shape_edits/` cases and the golden robot identical (116
  metric lines, all 0); unit 383 + parity 83 passed; linux-sanitize (gcc) the new unit and parity tests passed;
  clang-tidy and clang-format of `requirements-dev.in` clean on every changed C++ file (clang compile database); source
  rules, gersemi, ruff, ruff format, mypy, vulture clean; every `test_cpp_*.py` passed (`test_cpp_shape_edit_fixtures.py`
  8/8) with the libraries of `requirements.in`.
- Planted defects, 25, each fails a parity test: a negative layer start and stop read as slices, the part limit with
  `>=` and one higher, joints of two studs, the lowest layer pair skipped, parts joined at corners, a missing side
  neighbour, the wrong sheet direction and sheet test, only parts on top, the post not moved inside the grid, another
  distance, hanging cells of every layer, no stop at filled cells, the mean by a reciprocal, dropped cells put back or
  listed twice, the gap and column limits each on its own and one higher, the wrong column for a fill, box bounds off by
  one at either end, rows clipped with the columns' range. Cases were chosen with Python mutants first (post grids 71 and
  280 hold ties that only rounding breaks).
- Not verified: MSVC, macOS, Android, iOS, the recording on the PC (the numbers above come from a recording in the cloud
  with the pinned numpy, scipy and trimesh; the committed `parity_data/shape_edits/` is recorded on the PC).
- User actions: the commands in the final message (record fixtures, `--check`, build and test, `report.py`, pre-commit,
  PR).

## Gate P3 review (2026-12-23, Opus 5.5): PASSED
- Model rule PLAN 2.6: every gate review is Opus; this session is Opus 5.5. `main` at `ddabf9e` (P3.3, #62, seen with
  `git ls-remote`); C++ CI on `main` green (run 51395558509, read from the GitHub API: 16 of 16 jobs success,
  `cpp-passed` success; the last job, ios-simulator, ended 17:55 UTC).
- The gate: "the voxel grids of all three golden cases E0" (PLAN 6, P3; 4.2.1 rows "P3 mesh" and "P3 voxels"). For
  robot, frog and bear, each with tolerance 0 and an `EXPECT` per metric line, run in CI on Windows x64, Linux x86_64
  + arm64, macOS x86_64, the Android x86_64 emulator and the iOS x86_64 simulator (compiled only: macOS arm64, Android
  arm64, iOS device):
  1. `load_mesh`, `rotate_mesh`, `scale_mesh`: vertices bit-identical; the goldens turn by 90 degrees about X only, so
     D2 (1e-9 for other angles) never applies to them.
  2. trimesh's matrix after voxelising and fill, `downsample_voxels`, the grid, origin and pitch of `voxelize_mesh`:
     0 differing.
  3. The grid after `fix_gaps_and_pinholes`: robot = `ground_overhangs(grid, 2, 3)` alone, 0 cells differing; frog and
     bear: the recorded output is the input file (the stage changes nothing).
  4. `surface_mask` and the shell (`voxels_to_lego_units`): 0 differing.
- The stages chain: the fixture writer stores an array once by its sha256 (`stage_encoding.py`), so each stage's
  input is the same file as the previous stage's output (load -> rotate -> scale -> voxelize -> fix -> surface / shell).
- Added in the gate PR (user's yes 2026-12-23, test-only, as P1.4 and the Gate P2 fixes): the parity test
  `VoxelChainFixture.TheGlbFileGivesTheVoxelGridsOfTheGoldenBuilds` (`voxel_chain_fixture_test.cpp`) runs the voxel
  steps of `build_model` in C++ on their own outputs: the GLB file, the rotation, target studs, hollow flag and options
  of `build_model.json`, `voxelize_mesh` with `STUD_MM`, `ground_overhangs` when it is on, `surface_mask` and the shell.
  It refuses a golden case that turns on a step it does not run (thickening, sheets, prop, drop boxes, the cape gap).
  18 metric lines, all 0. Planted defects, each fails it: X and Y angles swapped, target studs + 1, no
  `ground_overhangs`, its minimum column = its maximum gap, the surface of the shell instead of the grid.
- Scope: `fix_gaps_and_pinholes` moved to P4.3 (user, 2026-12-21). Its P4.3 fixes are on in two goldens (robot:
  `open_gaps`, `fill_pinholes` 3, `join_corners` 3; bear: `fill_pinholes` 3) but change no cell there, which the
  recorded grids show. So the C++ voxel path gives the golden voxel grids, not yet every option; P4.3 adds the rest.
  Not a deviation: no value differs.
- Evidence (cloud): linux-gcc and linux-clang Release 468/468, gcc Debug and gcc linux-sanitize the new test passed
  (18 s in gcc Debug, 1.4 s Release); clang-tidy and clang-format of `requirements-dev.in` clean on the new file (clang
  compile database, `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`), gersemi on the changed CMakeLists.txt, source rules 0 findings.
  Not run in the cloud: MSVC, macOS, Android, iOS (CI on the PR), gcovr, Doxygen.
- Pins match the repo: submodules googletest, cgltf, json, picosha2 at the tags named in ARCHITECTURE.md, stb at commit
  `2186693`. No new fixture files: `parity_data` unchanged (FX1 counts start from the 937 files of P3.3).
  Merged afterwards: #63, `main` `d765768`, C++ CI run `51408249011` (result not checked, user 2026-12-23).
- No new trap for CHECK_LESSONS.md.

## FX1 fixture packing (2026-12-23, Sonnet 5.5): done in the branch, PR open
- Model rule PLAN 2.6: FX1 is Sonnet; this session is Sonnet 5.5. Gate P3 merged before the step: PR #63, `main`
  `d765768`, read from a fresh clone; its C++ CI run is `51408249011` (read from the GitHub API; the user chose not to
  wait for it, 2026-12-23: "it will pass", so its result was not checked here).
- Format (the user's yes, 2026-12-23; `cpp/tools/parity/fixture_pack.py`, ARCHITECTURE.md "Parity fixtures"): every
  folder of `parity_data` is one pack: `cases.json` (all cases of the folder with unchanged records, plus an index
  array name -> blob file, offset, size) and `arrays.<n>.bin` (the raw arrays, sorted by name, 8-byte aligned, a new
  blob before one would pass 1 MiB). Array names are the former file names without `.bin`. The GLB files, the three
  `build_model.model.json` and `option_defaults.json` stay single files. The pack depends on its content only (cases
  and arrays are sorted), not on the order of recording.
- `--check` compares a pack case by case and array by array, with the tolerances of D1 (`gaussian_filter.output.*`
  1e-12) and D2 (`trig_*`, `rotation_matrices.*` 1e-9) by array name; a line is `differs: numeric/cases.json: case
  gaussian_filter: array gaussian_filter.output.filtered.0`. C++: `Fixture(folder, case_name)` and
  `Fixture::case_names(folder)`; the reader's errors name the pack, the case and the array.
- Files before and after (`parity_data`): 937 -> 46, 10 216 122 -> 10 359 720 bytes, largest file 801 696 -> 1 021 200
  bytes (limit 1 048 576). Per folder, before -> after: bear 33 -> 5, frog 34 -> 5, robot 36 -> 5, numeric 237 -> 2,
  voxel_grids 195 -> 2, shape_edits 171 -> 2, voxels 105 -> 2, random 29 -> 2, mesh_edits 25 -> 2, colour 7 -> 2,
  mesh_rotation 7 -> 2, mesh 57 -> 14 (12 GLB files, `cases.json`, one blob), `option_defaults.json` 1 -> 1.
  `git status` shows 921 deleted files and the 30 new ones; the 16 single files are unchanged.
- Same values (cloud, Linux): a throw-away converter (not committed) built the packs from the old files with the
  same writer; a second throw-away script compared every record value and array byte of the old tree with the packs:
  224 cases and 921 array references, all equal. A fresh recording of the whole of Python (`--check`, 12 s) found the
  packs up to date, and is byte for byte the converted packs except the three blobs that hold the D1 / D2 arrays
  (`numeric`, `mesh_edits`, `mesh_rotation`: last-bit differences of numpy's exp, sin and cos between platforms, as
  before). The PC's own recording is the one to commit (commands in the PR text).
- Same tests: `itb_parity_tests` (linux-gcc Release) printed the same 439 `PARITY|` lines before and after (sorted,
  `diff` empty; P2 colour 7, numeric 5, options 5, random 4, stock 3; P3 mesh 94, voxels 321). 84 -> 90 parity tests:
  the 4 reader tests of the single-file format (missing stage file, not JSON, no output, missing array file) became
  10 for the pack (missing pack, not JSON, other format, no such case, case without output and named in the error,
  cases listed in order, arrays sharing a blob, array not in the index, array past the end of its blob, missing blob);
  all other tests are the same. ctest 468 -> 474, all pass.
- Planted defects (a throw-away script flips the last byte of one output array per case, in every case of one folder;
  0x40 instead of 1 for the gaussian arrays, where a 1-bit change of 0.0 stays under 1e-12; an output array that is
  also an input, because the writer stores equal arrays once, is skipped, since the change would hit the input too):
  all 12 folders make their tests fail, and every planted case is named by its metric line or failure text over its
  tolerance: shape_edits 58 of 58, voxel_grids 37 of 37, voxels 17 of 17, mesh 12 of 12, mesh_edits 11 of 11. The
  numeric (4 of 4 tests), random (3), colour (2) and mesh_rotation (1) tests name the function, one case each, as before
  the packing. Planted in robot, frog or bear, 8, 7 and 12 tests of the mesh, voxel, model and options suites fail.
- Python: the recorders keep their calls (`FixtureEncoder(pack_writer, ...)`, `pack.finish()`), `read_stage_record`
  and `read_fixture_array` keep their signatures; `tests/test_cpp_*.py` 15 files pass (27 in `test_cpp_stage_fixtures.py`,
  now with the pack layout, the 1 MiB split, the order independence and the case / array names of `--check`); ruff,
  ruff format, mypy and vulture clean, source rules 0 findings.
- Evidence (cloud): linux-gcc Release 474/474; clang-format 23.1.5 clean and clang-tidy 23.1.7 clean on the 15 changed
  `.cpp` files (clang compile database of `linux-tidy`, `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`; `fixture.hpp` checked with
  `--header-filter`). Not run: MSVC, macOS, Android, iOS (CI on the PR), clang Debug, sanitizers, gcovr, Doxygen, and
  the recording on the PC. The Android and iOS runners push the whole folder, so they need no change (the "fixtures
  exist" glob `*/*.json` still matches `cases.json`).
- Traps for CHECK_LESSONS.md: added (clang-tidy 23 findings on the first version, and a planted defect that is too
  small for a tolerance).
- Next step: P4.1 (Opus). CI1 (Sonnet) is still open; it can run any time.

## P4.1a colour sampling, part 1 (2026-12-24, Opus 5.5): done, merged (#65, `main` `c2ce460`)
- Model rule PLAN 2.6: P4.1 needs Opus; the session ran Opus 5.5. Plan agreed with the user (2026-12-24, "go"): P4.1 in
  two PRs, P4.1a (closest point, barycentric weights, the candidate triangles of the k-d tree) and P4.1b (face points,
  colour lookup, best distance, `--missing-rgb`, `fill_from_nearest`, golden sampled RGB). The PLAN.md CI1 row is set
  to done in the same branch (PR #64 was already merged).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Colour sampling (P4.1a)").
- Decision (user, 2026-12-24, decision card): deviation D3, equal squared distances of the k-d tree in proxy order
  (DEVIATIONS.md D3, with the measurements on the golden models). Everything else E0.
- Findings: trimesh's `closest_point` and `barycentric` are plain IEEE arithmetic except `np.dot` of two vectors, which
  is OpenBLAS's `ddot` and depends on the CPU (see "Second CI run" below; first port: `fma` into a sum that starts at
  +0.0, a first plain product gave -0.0 instead of 0.0 in 4385 of 300 000 fuzz cases). `np.dot(matrix, [1, 1, 1])` adds from the left without fused products. cKDTree's tree depends on
  `std::nth_element` / `std::partition` of the C++ library scipy was built with. All three golden models use vertex
  colours and no `--missing-rgb`.
- Throw-away fuzz (cloud, pinned numpy 2.2.6 / scipy 1.18.1 / trimesh 5.2.2, OpenBLAS 0.3.29 AVX-512 kernel): 300 000
  random and lattice triangles (2000 with A = B, 1000 with A = C, 1000 with all corners equal) and points: closest points
  and barycentric weights not bit-identical 0. Candidates: the face sample points of robot, frog and bear and 3000
  lattice points, lists differing from the D3 order 0.
- Planted defects (each fails the parity test): the corner A, corner B and corner C limits, the edge AB (start, end and
  area) and edge BC (area) limits, the degenerate-determinant limit, `ddot` without `fma` and starting at -0.0 (first
  port; after the second CI fix: a fused sum),
  no collapsed-triangle branch, another sum order inside the triangle, ties by highest proxy number. Not seen by any
  case (CHECK_LESSONS.md): the edge AC start and edge BC limits (an earlier region answers first; a mutant search of
  3000 lattice triangles found none) and the slack of the radius search (a safety margin).
- Evidence (cloud): linux-gcc and linux-clang Release 486/486 (unit + parity); linux-sanitize (gcc) the new unit and
  parity tests; clang-tidy 23.1.7 and clang-format 23.1.5 clean on every new C++ file (clang compile database), gersemi,
  source rules 0 findings; Doxygen 1.9.8 clean (after the first CI run); ruff, ruff format, mypy clean;
  `test_cpp_colour_sampling_fixtures.py` 7/7 (8/8 after the second CI fix).
- Not verified: MSVC, macOS, Android, iOS (CI), the recording on the PC after the second CI fix.
- First CI run (user, 2026-12-24): Doxygen failed on undocumented returns and on the members of the pimpl class in the
  `.cpp`; `--check` failed on the `normal` case, whose `standard_normal` inputs differ between Windows and Linux. Fixed:
  the tags added (Doxygen 1.9.8 clean in the cloud), the case renamed `unstructured` with integer draws scaled by
  `np.ldexp` (also the seeded cloud of the candidate cases); both traps are in CHECK_LESSONS.md. Re-recorded on the PC.
- Second CI run (user, 2026-12-24): `test_committed_fixtures_are_what_the_tool_writes` failed on Ubuntu 3.13 and
  Windows 3.12, passed on the other two jobs. Cause: `np.dot` in `barycentric` uses the OpenBLAS kernel of the runner's
  CPU (the PC and the cloud have AVX-512; Haswell, Zen and older kernels give other last bits in
  `barycentric_lattice` and `barycentric_unstructured`; reproduced in the cloud with `OPENBLAS_CORETYPE`). Decision
  (user, 2026-12-24, decision card "Plain sums in Python"): colour_sampling.py `barycentric` adds plain products from
  the left (`_sum_of_products`), `barycentric_weights` does the same (no `fma`). Python suite 84/84 (golden builds
  unchanged), the fixtures re-recorded and the same under the Haswell, Zen, SkylakeX, Sandybridge and Nehalem kernels,
  new test `test_another_openblas_kernel_writes_the_same_bytes` (fails with `np.dot` back), planted `fma` in
  `sum_of_products`: barycentric lattice 49 and unstructured 175 values differ; linux-gcc 486/486, clang-tidy and
  clang-format clean on `closest_point.cpp`. The mesh fixtures (P3) differ only under the Prescott kernel, which no
  supported CPU uses. Not a deviation: Python and C++ give the same bits on every CPU.
- Next step: P4.1b (Opus). `colour_at` uses `self.uv[triangle].T @ bary` (a BLAS product): run its fixture writer
  under two OpenBLAS kernels first (CHECK_LESSONS.md).

## P4.1b colour sampling, part 2 (2026-12-24, Opus 5.5): done, merged (#66, `main` `74a72d8`)
- Model rule PLAN 2.6: P4.1 needs Opus; the session ran Opus 5.5. Plan agreed with the user (2026-12-24, "go").
  P4.1a's PLAN.md row and State set to merged (#65, `main` `c2ce460`, read with `git ls-remote`; the PC had pulled it).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Colour sampling (P4.1b)").
- Kernel check first (user's request): every fixture writer run with `--check` under `OPENBLAS_CORETYPE=Nehalem` and
  the default kernel. `colour_at`'s `uv[triangle].T @ bary` gave other last bits under the AVX-512 kernel (SkylakeX,
  the PC and the cloud) than under every other kernel (matches the left-to-right sum in 77 % of 100 000 random cases,
  the others in 100 %). Decision (user, 2026-12-24, decision card "Plain sums in Python"): colour_sampling.py
  `colour_at` adds with `_sum_of_products`. Golden builds unchanged (vertex colours), suite 85/85.
- Found while checking kernels, not changed: the committed P3 mesh fixtures (`mesh/parent_child`,
  `mesh_edits/no_rotation`) differ under the Nehalem and Sandybridge kernels, not only Prescott (CHECK_LESSONS.md).
- Fixtures: new folder `parity_data/surface_colours/` (25 cases, 240 KB by `du -sh`), the same bytes under the
  default, Nehalem, Haswell, Zen and Sandybridge kernels; `_sample_surface_rgb` added to `RECORDED_FUNCTIONS`, so the
  golden packs grow by its stage (the sampler's float32 vertex colours and proxy ids; scipy's k-d tree is stored as
  `{"kd_tree_points": n}`, a new rule of `stage_encoding.py`): robot, frog and bear 2.4 -> 2.9 MB each, one blob file
  more each. `fixture_data_test.cpp` reads float32 arrays now. `canonical_candidates` of
  `colour_sampling_fixtures.py` is public (used by the new writer).
- Python quirks copied: a baseColorFactor whose RGB is all 0 or 1 is scaled by 255 (trimesh stores the factor as
  uint8); np.mod turns a tiny negative u into exactly 1.0 (last column); a mesh of one triangle fails (IndexError;
  C++: `itb::Error`).
- Planted defects (each fails a parity case): best distance kept as float64 (`float32_best_distance`), a later equal
  face wins (`equal_distances`), argmin taking the last equal candidate (golden robot 18, frog 19, bear 50 cells),
  fused or right-to-left uv sum (`colour_at_texture_seams`), wrap below 1.0 (`colour_at_texture_wrap_to_one`), no
  0-or-1 factor rule (`sample_texture_factor_of_ones`), vertex blend from the right or in float32 (golden and
  `colour_at_vertex_blend`), faces -x and +x swapped, `middle = centre` (`face_points_inexact_frame`), --missing-rgb
  limit exclusive, fill ignoring the target, v not flipped. Equivalent mutations, not defects (CHECK_LESSONS.md):
  centre from the pitch instead of `2 * half`, the factor divided in float64.
- Evidence (cloud): linux-gcc and linux-clang Release: unit 410/410, parity 93/93; linux-sanitize (gcc, the local
  flags of State) the new and P4.1a tests; clang-tidy 23.1.7 and clang-format 23.1.5 clean on the new and changed C++
  files (clang compile database); Doxygen 1.9.8 clean; gersemi; source rules 0 findings; ruff, ruff format, mypy,
  vulture clean; `test_cpp_surface_colour_fixtures.py` 13/13; `python tests/run_all.py` 85/85.
- Not verified: MSVC, macOS, Android, iOS (CI), the recording on the PC (the golden packs and `surface_colours` were
  written in the cloud; `--check` there matched the committed P1-P4.1a fixtures).
- Next step: P4.2 (Opus), palette matching incl. the k-means replica; run `notes/cpp_port/powf_check_windows.py` on the
  PC first (State).

## P4.2 palette matching (2026-12-24, Opus 5.5): done, merged (#67, `main` `ea036b1`)
- Model rule PLAN 2.6: P4.2 needs Opus; the session ran Opus 5.5 (the user switched with /model). Plan agreed with
  the user; one PR, no split (user, 2026-12-24). P4.1b's PLAN.md row and State set to merged (#66, `main` `74a72d8`,
  read from `main`'s git objects on the PC).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Palette matching (P4.2)").
- Validation gap closed first (user's request): public golden case `textured_robot` (`make_textured_fixture.py`: the
  robot with a 257 x 257 texture; every triangle's uv corners sit on one texel corner, so the texel read depends on
  the last bit of the barycentric sum). Its build differs between `fa93607` and `c2ce460` (P4.1a's barycentric
  change), and putting `np.dot` back, or P4.1b's `uv.T @ bary`, fails `test_golden_textured_robot`. A missing local
  golden case or model now fails outside GitHub Actions (`GITHUB_ACTIONS=true` skips); CLAUDE.md: every Python pipeline
  change runs the local case (copied from the PC in the cloud, deleted afterwards; the model is never named).
- Kernel check first (user's request): `make_stage_fixtures.py --check` under `OPENBLAS_CORETYPE=Nehalem` and the
  default kernel: only the known `mesh/parent_child` and `mesh_edits/no_rotation` differ under Nehalem; the new
  fixtures are the same under both (`test_cpp_palette_fixtures.py` writes them under Nehalem too).
- Found and decided (user, 2026-12-24, decision card "Fix Python, accept D4"): numpy's float32 power uses SVML on
  AVX-512 Linux (143 of the 2^24 enhanced colours changed; the PC's `powf_check_windows.py`: Windows numpy correctly
  rounded for all 16 331 L values, FMA3 on and off), so `enhance_colors` raises in float64 and rounds to float32;
  `np.argsort`'s default sort orders equal sizes by CPU, so `cluster_to_lego` sorts with `kind="stable"`; the CIEDE2000
  distances use numpy's SIMD / SVML float32 maths, so they are compared within 1e-5
  (DEVIATIONS.md D4; first 1e-4, tightened at the user's request "as strict as possible": the fixtures need 2.8e-6). Golden builds
  robot, frog, bear and textured_robot, and the local model, unchanged by both Python changes.
- New doc `PORTABLE_NUMERICS.md` (user's request): the Python operations whose bits depend on the CPU or OS and what
  to write instead; CLAUDE.md points to it.
- Fixtures: new folder `parity_data/palette_matching/` (`palette_fixtures.py`: 43 cases, 2 files, 236 KB: k-means
  incl. clamps, epsilon 0, empty clusters, K = N and the float-block case, CIEDE2000 incl. grey and half turns, nearest
  ids, enhance, cluster with 6 settings on 3 grids and the equal-sizes cut, regions); `enhance_colors` and
  `cluster_to_lego` added to `RECORDED_FUNCTIONS` (robot 2.9 MB, frog and bear grow likewise), new golden pack
  `textured_robot/` (3.4 MB, 971 lines of JSON: recorded without the packing stages, the output of `build_model` and
  the model file, `COLOUR_ONLY_CASES` of `make_stage_fixtures.py`; user's yes 2026-12-24, it saved about 11 000 lines).
  Written in the cloud.
- The first Windows CI run failed `test_cpp_palette_fixtures.py`: the recorded CIEDE2000 distances differ there (D4),
  so `fixture_compare.py` (`--check` and the fixture tests) accepts the `ciede2000_*` float32 arrays within 1e-5
  relative, as it does for D1 and D2; every other array stays byte for byte.
- Time box (PLAN 6, 1 day for exact k-means): met; the replica matched `cv2.kmeans` on 711 random cases (labels and
  compactness) before the fixture was written.
- Planted defects (each fails a test): compactness `<=` (parity), a running sum in `opencv_sum` (unit), a double sum
  of the k-means++ candidates (only after the new case `kmeans_float_blocks_of_the_centre_draw`), equal cluster sizes
  in another order (parity); float32 `powf` in `enhance_colours` is not caught on glibc, whose `powf` is correctly
  rounded (an equivalent mutation there).
- Evidence (cloud): linux-gcc Release unit 432/432 + parity 95/95 (ctest 528/528); linux-sanitize (gcc) the new tests;
  clang-tidy 23.1.7 (219 findings in the first draft, now 0) and clang-format 23.1.5 on the new and changed C++ files
  (clang compile database); Doxygen 1.9.8 clean; gersemi; source rules 0 findings; ruff, ruff format, mypy, vulture
  clean; `test_cpp_palette_fixtures.py` 7/7; `python tests/run_all.py` all passed; the local golden case passed.
- Not verified: MSVC, macOS, Android, iOS, linux-clang (CI), the recording on the PC.
- Planned (user, 2026-12-24): a small Sonnet step to write the fixture JSON compactly (shapes and number lists on one
  line, one brick per line): the same cases with about 8 to 10 times fewer lines in every pack.
- Next step: P4.3 (Opus), `surface_cleanup` and the single clean-up rules, incl. `fix_gaps_and_pinholes` from P3.3.

## P4.3a gap, pinhole and corner fixes (2026-12-24, Opus 5.5): done, merged (#68, `main` `e724a1a`)
- Model rule PLAN 2.6: P4.3 needs Opus; the session ran Opus 5.5 (the user switched with /model after the session
  had started on Opus 5.6). P4.2's PLAN.md row and State set to merged (#67, `main` `ea036b1`, read from `main` on the
  PC). Plan agreed with the user (2026-12-24, "go"): P4.3 in three PRs (P4.3a gap fixes; P4.3b `color_cleanup`,
  `trim_snap`, `surface_cleanup`; P4.3c `fur_ovals`, `hand_edits`, `cape_carve`), `denoise_voxel_colors` and
  `unify_layer_regions` not ported (off by module constants), the `fur_ovals` Python fix first in P4.3c.
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Gap, pinhole and corner fixes (P4.3a)").
- Kernel check first (user's request): `make_stage_fixtures.py --check` under the default kernel (SkylakeX) and
  `OPENBLAS_CORETYPE=Nehalem`, before porting and again with the new fixtures: only the known `mesh/parent_child` and
  `mesh_edits/no_rotation` differ under Nehalem. `test_cpp_gap_fix_fixtures.py` writes the new fixtures under Nehalem
  too.
- numpy calls of the ported code against PORTABLE_NUMERICS.md: only integer and boolean work (`label`, `convolve` of
  int32, `binary_fill_holes`, `np.lexsort` (stable), `bincount`, `isin`, `max` with the first of equal keys); nothing
  depends on the CPU or OS. Checked for the whole of P4.3: `fur_ovals.band_index` takes float64 `np.hypot` (libm): in
  6120 of 4 034 400 tried pairs of cell and band count (boxes up to 40 x 40, 1 to 6 bands) the radius lies exactly
  on a band edge, where a 1-ulp error would change the band (P4.3c fixes Python first); `color_cleanup.neutral_enclaves`
  compares float32 `np.hypot` chroma with 12 (nearest palette colour 13.53, safe); `.mean()` of booleans is an
  exact count over a whole number.
- Fixture inputs: seeded `RandomState.random_sample` compared with a share and `randint` colours, no float draws.
- Planted defects, 25, each fails the parity test: no check above or below a spur, `>=` for the part count, parts
  4-connected, spurs judged on the grid with earlier spurs removed (only within one layer: removing a layer's spurs
  before the next layer changes nothing, because a spur has no cell above or below), two side neighbours allowed;
  directions y before x, holes `<` the limit, the last of equal depths, neighbours before the sheet, neighbour counts
  refreshed after each cell, a line touching nothing filled, sheet without up and down; one diagonal only, a slab of
  one layer below or above, ties to the other row, the larger part, `>=` the part limit, bodies 26-connected, parts
  8-connected; no column colour, colour sources before the fixes, empty cells keeping a colour, drop boxes first.
- Evidence (cloud): linux-gcc and linux-clang Release unit 442/442, parity 97/97 (`GapFixFixture.*` 184 metric lines,
  all 0); linux-sanitize (gcc, the local flags of State) the new tests; clang-tidy 23.1.7 and clang-format 23.1.5 on
  every new and changed C++ file (clang compile database); Doxygen 1.9.8 clean; gersemi; source rules 0 findings; ruff,
  ruff format, mypy, vulture clean; `test_cpp_gap_fix_fixtures.py` 7/7; `python tests/run_all.py` all passed except
  `test_local_cases_exist` (the local model's files are on the PC only; this step changes no Python pipeline code).
- Size: 576 lines of library code without comments, above PLAN 2.2's 400.
- Not verified: MSVC, macOS, Android, iOS (CI), the recording on the PC (`gap_fixes` was written in the cloud; the
  committed fixtures of the other folders matched `--check` there).
- Next step: P4.3b (Opus), `color_cleanup`, `trim_snap` and `surface_cleanup`.

## P4.3b colour clean-up (2026-12-25, Opus 5.5): done, merged (#69, `main` `c741d65`)
- Model rule PLAN 2.6: P4.3 needs Opus; the session ran Opus 5.5. P4.3a's PLAN.md row and State set to merged (#68,
  `main` `e724a1a`, read from `main` on the PC). Plan agreed with the user (2026-12-25, "yes"): no Python change, one PR.
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Colour clean-up (P4.3b)").
- Kernel check first (user's request): `make_stage_fixtures.py --check` under the default kernel and
  `OPENBLAS_CORETYPE=Nehalem`, before porting and again with the new fixtures: only the known `mesh/parent_child` and
  `mesh_edits/no_rotation` differ under Nehalem. `test_cpp_colour_cleanup_fixtures.py` writes the new fixtures under
  Nehalem too.
- numpy calls of the ported code against PORTABLE_NUMERICS.md: `label`, `binary_dilation` / `binary_erosion`,
  `bincount`, `np.unique` + `argmax` (lowest of equal counts), `Counter.most_common` (first seen), `argsort(kind=
  "stable")`, `isin`, counts over counts compared with 0.9 / 0.7 / the area ratio in float64 (exact for the cases on
  the limit), EDT indices (`fill_from_nearest`). The only CPU- or OS-dependent call is the float32 `np.hypot` of the
  palette's Lab in `neutral_enclaves`: highest neutral 8.89 (Black, excluded anyway), lowest colourful 13.53 (Sand
  Green) against the limit 12, so no ulp error can move a colour; no Python change (user's yes). C++ uses float32
  `std::hypot` of the same Lab.
- Fixture inputs: text-layer scenes and seeded `randint` draws (`RandomState`), no float draws.
- Planted defects, 30, 29 caught (all by the parity test, 10 also by the unit tests): smooth `>` the majority, lowest of
  tied colours, read in place; absorb `<=` the size, first seen of tied colours, 26-connected for face; votes in face
  order, votes from masked cells; despeckle one pass, one neighbour enough, locked cells ignored, lowest of tied
  colours; neutral share `>`, dark share `>`, dark size `<`, painted cells ignored, chroma limit 14 (caught after the
  two Sand Green cases were added); trim fraction `>`, min cells `>`, busiest layer only, equal layers higher first,
  last of equal parts; snap gap `>=` the limit, upper of equal gaps, area ratio `>`, no same-body check, no overlap
  check; aliases reversed; trim not locked in the automatic clean-up. Not caught: `>` for `>=` at chroma 12, which
  cannot act (no palette colour has chroma 12).
- Evidence (cloud): linux-gcc and linux-clang Release unit 460/460, parity 99/99 (`ColourCleanupFixture.*` 328 metric
  lines, all 0; golden lines for robot, frog, bear and textured_robot); linux-sanitize (gcc, the local flags of State;
  `mesh_colours_test.cpp` also trips `-Warray-bounds` under ASan) unit 460/460 and the new parity tests; clang-tidy
  23.1.7 and clang-format 23.1.5 on every new and changed C++ file (clang compile database,
  `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`); Doxygen 1.9.8 clean; gersemi; source rules 0 findings; ruff, ruff format, mypy,
  vulture clean; `test_cpp_colour_cleanup_fixtures.py` 7/7; `python tests/run_all.py` all passed except
  `test_local_cases_exist` (the local model's files are on the PC only; no Python pipeline change).
- Size: 1210 lines of library code without comments (with includes and braces), above PLAN 2.2's 400; one PR as
  agreed.
- Not verified: MSVC, macOS, Android, iOS (CI), the recording on the PC (`colour_cleanup` and the golden packs were
  written in the cloud; re-record on the PC and run `--check` before committing).
- Next step: P4.3c (Opus), `fur_ovals` (Python fix of `band_index` first), `hand_edits`, `cape_carve`.

## P4.3c hand edits (2026-12-25, Opus 5.5): done, merged (#70, `main` `e95c1d4`)
- Model rule PLAN 2.6: P4.3 needs Opus; the session ran Opus 5.5 (the user switched with /model). P4.3b's PLAN.md row
  and State set to merged (#69, `main` `c741d65`, read from `main` on GitHub). Plan agreed with the user (2026-12-25,
  "go"): the `band_index` Python fix first, one PR.
- Python fix (proposed first, user's yes): `fur_ovals.band_index` takes exact integers (offsets and sizes doubled,
  squared radii compared as integers, `math.isqrt` for the band) instead of float64 `np.hypot`. Old and new give the
  same band for all 4 034 400 cells of boxes up to 40 x 40 with 1 to 6 bands (6440 of them exactly on a band edge or
  the rim); the new regression test patches `np.hypot` one ulp low and fails before the fix; `run_all.py` 88/88 and
  the local golden case identical (its files copied from the PC, run, deleted).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Hand edits (P4.3c)").
- Kernel check first (user's request): `make_stage_fixtures.py --check` under the default kernel and
  `OPENBLAS_CORETYPE=Nehalem`, before porting and again with the new fixtures: only the known `mesh/parent_child` and
  `mesh_edits/no_rotation` differ under Nehalem. `test_cpp_hand_edit_fixtures.py` writes the new fixtures under
  Nehalem too.
- numpy calls of the ported code against PORTABLE_NUMERICS.md: `np.isin`, boolean masks, `argwhere`, `np.roll` of
  booleans, `.mean()` of booleans (a pairwise sum of 0 / 1, exact, divided by the count: correctly rounded),
  `int(n * height)` (one IEEE product, truncated), `surface_mask`, EDT indices (`fill_from_nearest`). The only CPU- or
  OS-dependent call was the float64 `np.hypot` of `band_index` (fixed in Python first; new line in
  PORTABLE_NUMERICS.md).
- Fixture inputs: block scenes and seeded `randint` draws, no float draws.
- Planted defects, 28 on the final code, 26 caught (all by the parity test, 12 also by the unit tests): centre shifted
  half a cell, one-cell box half-size 1, wall run past an empty cell, wall one cell too deep, fur read on the last wall
  cell, front scanned from the wrong end, wall cells counted as front cells, negative box start clipped to 1, fur
  taken once for all ovals, first filled cell not skipped; paint-deep ignored, box x clipped by rows, shell 0 painting
  nothing deep, aliases skipped, hidden cells not filled, paints before ovals; sides y+ before y-, tie to the last
  side, grid border not exposed, no body behind the gap, cape colour read on the gap cell, kept cape cells as colour
  sources, old surface cells recoloured, gap keeping its colour, height rounded, hole behind the gap not checked. Not
  caught: `>=` for the rim test and no cap of the band, which cannot act (no cell lies exactly on the rim: doubled
  offset and size always differ in parity; checked for boxes up to 200 x 200). The cap stays as a safety net (user,
  2026-12-25).
- Evidence (cloud): linux-gcc and linux-clang Release unit 474/474, parity 101/101 (`HandEditFixture.*` 133 metric
  lines, all 0; golden `_finish_colours` lines for robot, frog, bear and textured_robot); linux-sanitize (gcc, the local
  flags of State) unit 474/474, parity 101/101; clang-tidy 23.1.7 and clang-format 23.1.5 on every new and changed C++
  file (clang compile database, `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`); Doxygen 1.9.8 clean, and with the anonymous
  namespaces of the new files and tests every helper has `@param` / `@return`; gersemi; source rules 0 findings;
  ruff, ruff format, mypy, vulture clean; `test_cpp_hand_edit_fixtures.py` 7/7; `python tests/run_all.py` 88 of 89
  (`test_local_cases_exist` fails: the local model's files were deleted after its own run, which passed).
- Size: 514 lines of library code without comments, above PLAN 2.2's 400; one PR as agreed.
- Not verified: MSVC, macOS, Android, iOS (CI), the recording on the PC (`hand_edits` and the golden packs were
  written in the cloud; re-record on the PC and run `--check` before committing).
- Next step: Gate P4 (Opus): colour grids of all three golden cases E0.

## Gate P4 review (2026-12-25, Opus 5.5): PASSED
- Model rule PLAN 2.6: every gate review is Opus; the session ran Opus 5.5 (the user switched with /model). P4.3c's
  PLAN.md row and State set to merged (#70, `main` `e95c1d4`, read from `main` on GitHub). Plan agreed with the user
  (2026-12-25, "yes, go"), including a negative test of the chain's guard besides the planted defects.
- CI on `main` at `e95c1d4`: green on the user's word (2026-12-25). Read from the GitHub API during the review: 19 of 20
  check runs success (Python `checks` x4, C++ `changes`, desktop x5, quality x5, Android x2, ios-device, parity),
  ios-simulator still running. The job summaries (the parity report) need a login: the report itself was checked
  locally (`report.py`: 1243 metrics, 779 of them "P4 colours", 0 outside tolerance), and every desktop, Android and
  iOS job appends it to its summary.
- The gate: "colour grids of all three golden cases E0" (PLAN 6, P4; 4.2.1 rows "P4 colours"). Each colour stage of
  robot, frog, bear and textured_robot is compared with tolerance 0 on Python's recorded input (P4.1a-P4.3c), and now
  also chained.
- Kernel check before any change (user's request): `make_stage_fixtures.py --check` (every fixture writer) up to date
  under the default kernel; under `OPENBLAS_CORETYPE=Nehalem` only the known `mesh/parent_child` and
  `mesh_edits/no_rotation` differ. Nothing was re-recorded.
- Added (test-only, as Gate P3): `ColourChainFixture.TheVoxelGridGivesTheColourGridsOfTheGoldenBuilds`
  (`colour_chain_fixture_test.cpp`) runs the colour steps of `build_model` in C++ on their own outputs, from the GLB
  file: `voxelize_mesh`, `surface_mask`, `sample_surface_rgb` (frame from the voxeliser), `fill_missing_data`,
  `enhance_colours` + `cluster_to_lego`, the trim rings (`trim_ring_mask`, `snap_trim_to_rings`,
  `recolour_from_neighbours`), smoothing, absorbing, the rings again, `apply_automatic_colour_cleanup`, `clear_strays`,
  `finish_colours`, the cape gap when on, `fix_gaps_and_pinholes`. 20 metric lines (sampled RGB, k-means ids, ids of
  `assign_voxel_colors`, grid and colours after `fix_gaps_and_pinholes`, per case), all 0. A build with a step the
  chain does not run (thickening, sheets, the prop, `--color-groups 0`) fails it;
  `ColourChainFixture.RefusesABuildWithAStepTheChainDoesNotRun` checks that guard. The golden helpers of
  `VoxelChainFixture` moved to `tests/parity/golden_build.hpp` / `.cpp` (shared, now documented).
- Planted defects, 22 in the chain, 15 caught: enhance skipped, allowed colours ignored, max colours 2, frame origin
  wrong, smooth majority 3, absorb 26-connected, absorb skipped, rings not set again, trim rings skipped, snap skipped,
  clean-up rules skipped, `finish_colours` on the surface only, `finish_colours` skipped, fixes off, sampling on every
  filled cell. Not caught, because they cannot act on the goldens (checked on the recorded stages): max colours
  ignored (k-means gives at most 8 colours), smoothing one pass more or less (pass 2 changes no cell in any golden),
  `clear_strays` skipped (it clears 0 cells in bear), strays not recoloured after snapping (snapping leaves no
  strays), trim min cells 1 and min fraction 0.9 (bear's rings and strays unchanged). The per-stage synthetic fixtures
  cover these.
- Evidence (cloud): linux-gcc Release 578/578, linux-clang Release the two chain tests; clang-tidy 23.1.7 and
  clang-format 23.1.5 on the new and changed files (clang compile database, `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`);
  Doxygen 1.9.8 clean on `Doxyfile`, and with `EXTRACT_ANON_NSPACES = YES` on the new and changed test files; gersemi;
  source rules 0 findings; ruff check and ruff format on the whole repo clean. No Python change, so the local model
  was not run. Not run in the cloud: MSVC, macOS, Android, iOS, linux-sanitize, coverage (CI on the PR).
- No deviation, no fixture change. New trap in CHECK_LESSONS.md: `std::span` has no `at()` before C++26.
- Next step: P5 (Opus), packing, first module `layer_packer`.

## FX2 compact fixture JSON (2026-12-25, Sonnet 5.5): done, merged (#72, `main` `d78d014`)
- Model rule PLAN 2.6: FX2 was not in the table; its heading says Sonnet and the user named Sonnet ("FX2 (Sonnet)"),
  so it was added to the Sonnet row; this session is Sonnet 5.5. Gate P4 merged before the step: PR #71, `main`
  `30d348e` (read with `git ls-remote`); its PLAN row and the State are set to merged.
- Change: `cpp/tools/parity/compact_json.py` (`compact_json_text`) writes the cases of `cases.json`: a list of numbers
  is one line, an object or list that fits in 120 characters (a brick, an array entry) is one line, anything longer has
  one member per line. `fixture_pack._pack_text` uses it instead of `json.dumps(indent=1)`. Nothing else changed: the
  C++ reader, `fixture_compare.py`, the tolerances and the recorders are untouched; the three `build_model.model.json`
  stay as `model_json.py` writes them (git shows no change).
- Lines of `cases.json` before -> after (bytes in brackets): bear 13 004 -> 1 981, frog 32 413 -> 4 024, robot 13 401 ->
  2 034, colour_cleanup 12 572 -> 3 726, shape_edits 9 654 -> 2 020, hand_edits 6 216 -> 2 103, gap_fixes 4 741 ->
  1 471, numeric 2 875 -> 749, voxel_grids 2 304 -> 824, surface_colours 1 567 -> 438, palette_matching 1 521 -> 537,
  textured_robot 1 242 -> 641, voxels 1 125 -> 393, mesh 448 -> 193, colour_sampling 439 -> 151, random 392 -> 139,
  mesh_edits 301 -> 125, colour 115 -> 46, mesh_rotation 66 -> 27. Total 104 396 -> 21 622 lines, 1 592 101 ->
  1 135 312 bytes. What is left is mostly the one line per array of the index and one line per brick (frog 4 024:
  about 570 bricks in each of several cases).
- Same content (cloud): every rewritten pack parses to exactly the same JSON as before; the `arrays.<n>.bin` files are
  byte for byte the same (`git status`: only the 19 `cases.json`); the largest fixture file is 866 784 bytes (limit
  1 048 576). `itb_parity_tests` (linux-gcc Release, 103 tests) printed the same 1243 `PARITY|` lines before (old
  files) and after (sorted, `diff` empty), and `report.py` gives the same table (1243 metrics, 0 outside tolerance).
  A fresh recording (`--check --keep-fresh`) has the committed `cases.json` of all 19 folders byte for byte.
- `--check` before any change, on the old tree, and after: default kernel "up to date" both times; with
  `OPENBLAS_CORETYPE=Nehalem` the same two known files differ both times (`mesh/parent_child`,
  `mesh_edits/no_rotation`). `--check` compares parsed packs, so it cannot see the text format: the new test
  `tests/test_cpp_compact_json.py` (7 tests) does, including "every committed pack is exactly what the writer writes".
- Planted defects (the committed `cases.json` edited, then `--check` and `itb_parity_tests`): a changed value (robot,
  shape_edits), a dropped brick line (frog), a dropped case (bear, numeric): all five make `--check` exit 1 with the
  case named, and C++ tests fail (robot 4, frog 6, bear 2, numeric 2, shape_edits 2). A first plant in shape_edits matched nothing and was found by its
  own exit code (trap in CHECK_LESSONS.md).
- Python: ruff check and format, mypy (as pre-commit: `mypy` without arguments) and vulture clean; `tests/run_all.py
  --fast` 87 of 87 pass; every `tests/test_cpp_*.py` passes. No pipeline change, so the local model was not run. No C++
  change: Doxygen and clang-tidy not needed. Not run: MSVC, macOS, Android, iOS (CI on the PR).
- Generating fixtures at test time and deleting them afterwards (user's question, 2026-12-25) was considered and not
  done: the Android, iOS and MSVC jobs run only C++ against committed files and have no Python with trimesh. The
  bit-exact check of the committed files stays `make_stage_fixtures.py --check` (CI job and PC). Written into
  ARCHITECTURE.md "Parity fixtures" and CHECK_LESSONS.md "Compact fixture JSON"; CLAUDE.md points to it.
- Open: `palette_matching/arrays.0.bin` of a fresh cloud recording differs from the committed one (as at the
  baseline, `--check` accepts it); the numeric, mesh_edits and mesh_rotation blobs differ as before (D1 / D2).
- Next step: P5 (Opus), packing.

## P5.1 layer packer (2026-12-25, Opus 5.5): done, merged (#73, `main` `239dd2b`)
- Model rule PLAN 2.6: P5 needs Opus; the session ran Opus 5.5 (the user switched with /model). FX2 merged before the
  step: #72, `main` `d78d014` (read from the user's local `main`); its PLAN row and the State are set to merged. Plan
  agreed with the user (2026-12-25, "go"): one PR, no Python change.
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Layer packer (P5.1)"). The ledger half of `Stock`
  came with it (`stock_ledger.hpp`, `Stock::used`); `give` and the L-piece ledger wait for the steps that use them.
- numpy calls of the ported code against PORTABLE_NUMERICS.md: slices, `.all()`, `np.unique` of int ids (a count only),
  `np.where` and comparisons of uint8: all exact; the only floats are the scores (sums of areas and multiples of 0.5).
  The fixture writer draws integers only; its output is the same under `OPENBLAS_CORETYPE=Nehalem`.
- Fixtures: `parity_data/layer_packer/` 163 cases (cases.json 2 248 lines; 321 033 bytes by `du -cb`). A first version
  had 513 cases and 10 583 lines (one case per golden layer, cells copied, None inputs written); on the user's word
  ("optimize for lines, what can be generated should be generated") a golden case now holds all layers of a model and
  names the golden pack and `stock.csv`, which the C++ test reads; bands are one case per grid; None inputs are left
  out. Guard against a repeat: `MAX_PACK_LINES` (4 100) in `test_cpp_compact_json.py` and CHECK_LESSONS.md "Fixture
  size". Content: every style on
  seeded layers and a strip layer, with and without a layer below, layers over their own packing (stacks), edge cases
  (empty, all hidden, one row, one column, a checkerboard), every buy rule and fallback with a fresh and a used stock,
  hidden-only layers (ties of `any_owned_colour`, a stock that runs out), equal-area stock sizes, a stack against single
  studs; every layer of robot (48), frog (48) and bear (56) packed over the layer below, robot also with the public stock
  (hidden cells WILD, colours as fallback) under each buy rule; `brick_band` of every layer and `harmonize_bands`
  of three seeded grids and robot. `make_stage_fixtures.py --check` in the cloud (numpy of `requirements.txt`, trimesh
  installed): up to date, the new folder written from the freshly recorded golden packs.
- Python mutants (copied into `layer_packer.py` / `stock.py`, fixtures written again): 30 of 31 change the fixtures
  (tie `>=`, key order, bonus 1.0 / 2.5, penalties 0 / 1, per-stud penalty 0, scan order, free run, thin strip along x
  only or from the rectangle's row, phase axis, beyond-cell checks, edges when flipped, tier order, exhausted rule,
  fallback cell, standard-size check, no `any_owned_colour`, no `take`, `any_owned_colour` tie, `sizes_with` orders,
  `colour_has_stock` without the used ledger, harmonize tie, band colour order, band agreement, stack test by size only,
  bonus capped at 1); the 31st (the order of the visible cells in `visible_colour`) cannot change a result. Run on the
  first version of the pack; the smaller pack holds the same results, regrouped, and was not mutated again.
- Planted C++ defects, each fails the parity test on the smaller pack (metric lines over 0 of 387): tie `>=` (204), key
  order (3), bonus 1.0 (10), penalty 1.0 (3), scan order (252), free run (62), phase axis (36), fallback cell (12),
  `any_owned_colour` tie (12), `sizes_with` width order (3), `colour_has_stock` without the used ledger (39), harmonize
  tie (3), band colour (4), standard-size check (54), no `take` (187), piece ids not deduplicated (130), thin strip from
  the rectangle's row (16).
- Checks in the cloud: ctest 593/593 (clang Release, `-Werror`), linux-sanitize (gcc, ASan + UBSan) of the new unit
  and parity tests, clang-tidy and clang-format of `requirements-dev.in` on a clang compile database
  (`-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`), Doxygen 1.9.8 (`doxygen Doxyfile` clean; the new files once more with
  `EXTRACT_ANON_NSPACES = YES`: every helper has `@param` / `@return`), gersemi, source rules, ruff and mypy on the whole
  repo, vulture, `test_cpp_layer_packer_fixtures.py` 11/11 and the other `test_cpp_*.py`. Not run: MSVC, macOS,
  Android, iOS, the recording on the PC, the full Python suite (no pipeline change).

## P5.2 assembly, retile_setting and placement (2026-12-25, Opus 5.5): done, merged (#74, `main` `9afdb65`)
- Model rule PLAN 2.6: P5 needs Opus; the session ran Opus 5.5. P5.1 merged before the step: #73, `main` `239dd2b`
  (read from the user's local `main`); its PLAN row and the State are set to merged. Plan agreed with the user
  (2026-12-25, "go"): one PR, no Python pipeline change (so no run of the local model).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Assembly, retile setting and figure packing
  (P5.2)"). Scope of `placement`: only the figure packing (`_Packer`, both orders, `_packing_colours`, the joint
  counts); the stand is P6, the passes after packing are P5.3-P5.5. Of `analysis/stability.py` only `analyse_graph`
  (new module `itb::analysis`, PLAN 2.5 item 4: diagram and table updated).
- Order: Python's contact lists are dicts; a contact set again keeps its place, a removed one comes back last
  (`ContactList`). Tarjan's walk follows that order, so the bridge list and the component ids match Python's exactly;
  the fixtures check the contact graph in list order after every edit script.
- Fixtures: `parity_data/placement/` 23 cases (cases.json 348 lines), `parity_data/assembly/` 10 cases (cases.json 348
  lines); 640 647 bytes by `du -cb` for both. A golden case names the golden pack, stage and `stock.csv`; the final
  pieces of a model are read from the pack, only the figure pieces (before repair, not in any pack) are stored.
  Seeded cases store only the settings that differ from `BuildOptions()`. Every golden assembly case runs a seeded
  edit script of 60 steps (remove, add, `to_plates`, grow, log, rollback) and checks the result and both scores after
  each step.
- Planted defects (Python and C++), all reverted: caught except two that cannot change a result (`z < base_layers` as
  `<=` in `is_footing`: a piece at the base top has no piece below in the base; one piece below as `>= 1`). The scene
  `two_equal_parts` was added for the main-part tie, the base colours output for the strict base colour.
- Checks in the cloud: ctest 634/634 (clang Release and gcc Release, `-Werror`), parity `AssemblyFixture.*` 108 and
  `PlacementFixture.*` 128 metric lines, all 0, `LayerPackerFixture.*` still 0 after its helpers moved to
  `packing_checks`; clang-tidy 23 and clang-format 23 on a clang compile database (`-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`):
  0 findings; Doxygen 1.9.8 clean; gersemi, source rules, ruff and mypy on the whole repo, vulture;
  `test_cpp_assembly_fixtures.py` 10/10, `test_cpp_placement_fixtures.py` 8/8, `test_cpp_layer_packer_fixtures.py`,
  `test_cpp_compact_json.py`, `test_cpp_stage_fixtures.py`, `test_cpp_source_rules.py`. Not run: MSVC, macOS,
  Android, iOS, sanitizers, `make_stage_fixtures.py --check` and the recording on the PC.

## P5.3 joint_retile and tie_repair (2026-12-25, Opus 5.5): done, merged (#75, `main` `1ea5a0f`)
- Model rule PLAN 2.6: P5 needs Opus; the session ran Opus 5.5. P5.2 merged before the step: #74, `main` `9afdb65`;
  its PLAN row and the State are set to merged. Scope agreed with the user (2026-12-25): one PR for both modules ("I
  don't have time for 3 PRs"), results exact with Python; no Python pipeline change (so no run of the local model).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Joint re-tiling and tie repair (P5.3)"). The C++
  files stay under 600 lines: `tilings.cpp`, `joint_retile.cpp`, `tie_candidates.cpp`, `tie_region.cpp`,
  `tie_growth.cpp`, `tie_repair.cpp` (private header `tie_candidates.hpp`), `python_set.hpp/.cpp`.
- Order: tie_repair.py walks Python sets (the hanging side, a loose group's `set(frozenset(...))`, the growth pairs,
  the cells a re-tiling clears), and their order decides which repair is tried first and the order of the contact
  lists after a rollback. `PythonSet` copies CPython 3.12/3.13 `setobject.c` (hashes, probing, resizes, `set_merge`);
  the fixtures check it against CPython for drawn sets of ints and pairs. With insertion order instead, many golden
  repairs differ.
- Fixtures: `parity_data/tie_repair/` 30 cases, cases.json 568 lines, 513 775 bytes by `du -cb`. 18 golden cases
  (robot, frog, bear: the build's own repair, hang_min 1, the stock switched, no ties, figure pieces only, a retile
  box) name the golden pack, stage and `stock.csv` and store only the stand's pieces and the ledger; the C++ test packs
  the figure itself. Four seeded scenes (`SCENES`) store their cells and pieces: the golden models never meet the
  ordering details they show. Six tiling cases and two set-order cases. The grid after repair is not stored: the test
  derives it from the input grid, the dropped pieces and the pieces after repair (the writer asserts that rule).
- Planted defects (Python and C++), all reverted, all caught but two that cannot change a result: `in_rest` of a
  footing as always true (the root is excluded as hanging first) and the re-merge test `>` as `>=` (a merge changes
  the used pieces by -2, so owned in use and need cannot both stay equal). The 6th tie option, `set(frozenset)` copy
  order, the layer above before the one below, and the cell order of a re-tiling's removals were caught only after the
  seeded scenes were added (found by a search of 60 seeds with Python mutants).
- Checks in the cloud: ctest 653/653 (clang Release and gcc Release, `-Werror`), parity `TieRepairFixture.*` 222 metric
  lines, all 0; clang-tidy 23 and clang-format 23 on a clang compile database (`-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`): 0
  findings; Doxygen 1.9.8 clean; gersemi, source rules, ruff and mypy on the whole repo, vulture;
  `test_cpp_tie_repair_fixtures.py`, `test_cpp_compact_json.py`, `test_cpp_source_rules.py`. Not run: MSVC, macOS,
  Android, iOS, sanitizers, `make_stage_fixtures.py --check` (the cloud has opencv-python-headless, the golden builds
  need opencv-python) and the recording on the PC.

## P5.4 anchor_floating, merge_plates and cleanup (2026-12-25, Opus 5.5): done, merged (#76, `main` `c57dd27`)
- Model rule PLAN 2.6: P5 needs Opus; the session ran Opus 5.5. P5.3 merged before the step: #75, `main` `1ea5a0f`
  (read from the user's local `main`); its PLAN row and the State are set to merged. Plan agreed with the user
  (2026-12-25, "go"): one PR; no Python pipeline change (so no run of the local model).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("Anchoring, plate merging and the 1x1 clean-up
  (P5.4)"). `repair` now runs `cleanup_small`; the tie_repair fixtures and the C++ test no longer switch it off, so the
  golden repairs are those of the builds.
- Order: `set(sizes) | set(ANCHOR_EXTRA_SIZES)` keeps CPython's order (`PythonSet::update`, checked against CPython
  3.13 values in the unit tests); the size order the anchoring hands its re-tilings is stored as two cases.
- Fixtures: `parity_data/anchor_merge/` 29 cases, cases.json 423 lines, 625 263 bytes by `du -cb`: 18 golden cases name
  their tie_repair case (Python's pieces after that repair, its grid derived, the golden visible cells, hang_min and
  ledger), three with `--anchor-floating 1`, six seeded block scenes (`SCENES`: grid and pieces only), two size orders.
  The writer checks that robot's and bear's builds hand the passes exactly the own repair case's pieces and ledger.
  `parity_data/tie_repair/` 32 cases, 624 lines, 507 803 bytes (two clean-up block scenes, `CLEANUP_SCENES`).
- Planted defects: Python 68 mutants of the three modules, C++ 30. Caught: every one that can change a result, except
  three clean-up details that no golden case and no block scene of 250 seeds reaches (the score sort of the candidate
  tilings, the changed-joint mask of the seam count, the window one stud around the group); C++ "candidates unsorted"
  is the first of them. Cannot change a result: the order the stock gives back or takes pieces when the counts are
  the same, the trial list's order, all sizes in the clean-up (the search only places fitting ones), the duplicate
  filter of the eight variants, `floating_after` as floating before minus re-tilings (a re-tiling anchors exactly
  its own piece in every case and scene), the sizes set union order (both orders equal for the reachable size lists) and 400 vs
  399 tilings (no region reaches 400). The block scenes were added for the 20-tiling limit, the 1x1 tie-break, the
  region limits 15 and 17, the take-before-give stock order, the merge score check, a group of exactly 30 cells and
  the removal order of a re-tiling.
- Checks in the cloud: ctest 665/665 (gcc Release, `-Werror`), clang Release unit 556 and parity both fixtures; parity
  `AnchorMergeFixture.*` 178 and `TieRepairFixture.*` 242 metric lines, all 0; clang-tidy 23 and clang-format 23 on a
  clang compile database (`-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`): 0 findings; Doxygen 1.9.8 clean; gersemi, source
  rules, ruff and mypy on the whole repo, vulture; `test_cpp_anchor_merge_fixtures.py`, `test_cpp_tie_repair_fixtures.py`,
  `test_cpp_compact_json.py`. Not run: MSVC, macOS, Android, iOS, sanitizers, `make_stage_fixtures.py --check` and the
  recording on the PC.

## Speed step (Sonnet 5.5, 2026-12-25): done, merged (#77, `main` `96a8a49`)
- Rule (user, 2026-12-25): no test, test count or acceptance criterion changes; fixture bytes and metric lines stay.
- Measured before (cloud, 4 cores): `make_stage_fixtures.py --check` 96 s (tie_repair 59 s, anchor_merge 15 s, the
  three goldens about 12 s, every other pack under 3 s); `test_cpp_tie_repair_fixtures.py` 183 s (three builds of the
  pack), `test_cpp_anchor_merge_fixtures.py` 32 s (two builds), every other fixture test under 8 s. A profile of the
  tie_repair pack: the time is the Python pipeline (`stability.analyse_graph`, `joint_retile.try_retile`, `cleanup`),
  not the fixture code. CI (C++ run #144, 16 min): ios-simulator 15 min 43 s (Test 7 min 1 s, Build 5 min 14 s),
  linux-tidy 13 min 36 s (clang-tidy build 13 min 2 s), macos 11 min 1 s (Build 9 min 49 s), ios-device 10 min 19 s,
  windows-msvc 7 min 13 s, linux-coverage 4 min 24 s, parity 1 min 39 s.
- Changes: `cpp/tools/parity/parallel_jobs.py` (`run_jobs`: the independent cases of a pack in spawned worker
  processes, results in job order; `ITB_PARITY_JOBS=1` runs in one process). `tie_repair_fixtures.py` and
  `anchor_merge_fixtures.py` build their golden variants and scenes as jobs (one pool per pack). The two fixture tests
  build the cases once (`_cases()`) and write the fresh folder from them with `write_records`; the tie_repair "two runs"
  test still builds a second time. `Assembly._link` counts studs with a `Counter` instead of `np.unique` (same order,
  by piece number). CI: linux-tidy gets ccache (the compile half; clang-tidy runs again on every file), the macOS
  desktop job builds x86_64 only (the runner is Intel; the arm64 sources are still compiled by ios-device).
- Measured after: `--check` 46 s, tie_repair pack 27 s, anchor_merge pack 8 s, tie_repair test about 50 s,
  anchor_merge test about 12 s (7 and 11 tests, as before); `tests/run_all.py` 151 s -> 117 s. `--check`: fixtures up to
  date (same bytes); the golden builds and the local model pass. The `_link` change is worth about 5 to 10 % of the
  pack time (timings vary by that much between runs).
- Measured in PR #77 (C++ CI run 148, 22 min 9 s against 16 min 11 s for run 144: runner noise of at least 5 min; the
  tidy ccache run was cold, the macOS x86_64-only build gave no gain: Build 9 min 30 s against 9 min 49 s). The longest job
  is always ios-simulator: Test on the simulator 9 min 38 s (boot about 1 min, then 97 test programs one after another
  with `simctl spawn`, about 5 s each; the same tests take 1 min on macOS).
- iOS (user, 2026-12-26): `run_ios_simulator_tests.py` runs the test programs 4 at a time (`--jobs`), each one's output
  printed in name order; the two C++ tests that write files name them after the running test, so programs do not clash.
  `test_cpp_ios_tests.py`: 8 -> 9 tests. Measured (run 51918221954): the Test on the simulator step dropped from 9 min
  38 s to under 45 s. An early `simctl boot` before the build was tried and removed: it made Configure 5 min 52 s
  (1 min 40 s without it) and Build 10 min 17 s (6 min 38 s on ios-device), more than the 1 min boot it saves.
- Not done: a change of `stability.analyse_graph` (ruff's complexity limit stops a faster loop; the graph is rebuilt
  for every candidate in `try_retile`, an incremental analysis would be a pipeline change of its own), the golden
  records of `make_stage_fixtures.py` (about 12 s, sequential), the iOS simulator test step (needs its log).

## P5.5 l_pieces, accents and accent_merge (2026-12-26, Opus 5.5): done, merged (#78, `main` `941995b`)
- Model rule PLAN 2.6: P5 needs Opus; the session ran Opus 5.5. The speed step merged before the step: #77, `main`
  `96a8a49` (read from the user's local `main`); its PLAN row (SP1) and the State are set to merged. Plan agreed with
  the user (2026-12-26, "go"): one PR; no Python pipeline change (so no run of the local model).
- What was built: see the PLAN.md Status row and ARCHITECTURE.md ("L pieces and accents (P5.5)"). The P5.2 unit test
  `AnAttachedStockFollowsEveryChange` expected a throw for an L piece; it now checks `l_used` (not a parity check).
- Fixtures: `parity_data/l_accents/` 36 cases, cases.json 697 lines, 459 917 bytes by `du -cb`: 22 L cases name their
  anchor_merge case (each golden variant, `l_rich` with owned L pieces of every wanted colour and two hidden-only
  colours, robot with a skip box over its first L piece; the public stock owns corner plates of two colours only), 8
  accent cases name their L case (each golden model; robot also with four other fronts and without a stock), two
  seeded L block scenes (a brick L replacing plates, gains up to 5, stability refusals; the second with a skip box
  just beside its first L) and four merge scenes (orientation order twice, corners row by row, an L piece never
  merged). The writer checks that robot's build hands the L pass the own anchor_merge case's pieces and ledger and
  that the pass gives the build's final pieces.
- Planted defects: Python 44 mutants of the five modules, C++ 15. Caught: every one that can change a result (the
  first run left nine survivors; the block scenes, the merge scenes, an x half-box for the 1x2 accent and a Chrome
  Silver special with fewer owned than listed were added for them). Cannot change a result: the member size limit
  (a larger piece never lies inside an L with another), the notch as last sort key (two candidates never share the
  rest), the x0 range start, the trial list's order, the duplicate check and the set order of the orientations when
  only the insertion order changes (`PythonSet` orders by hash). The C++ `give_brick` key drop at 0 is caught by the
  unit tests only (no fixture gives an L piece back).
- Checks in the cloud: ctest 684/684 (gcc Release, `-Werror`; clang Release); parity `LAccentFixture.*` 250 metric
  lines, all 0; clang-tidy 23 and clang-format 23 on a clang compile database (`-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`):
  0 findings; Doxygen 1.9.8 clean; gersemi, ruff and mypy on the whole repo, vulture; `make_stage_fixtures.py --check`
  (fixtures up to date, 62 s); `test_cpp_l_accent_fixtures.py` (9 tests, 6 s), `test_cpp_compact_json.py`. Not run:
  MSVC, macOS, Android, iOS, sanitizers and the recording on the PC.

## Gate P5 review (2026-12-26, Opus 5.5): PASSED
- Model rule PLAN 2.6: every gate review is Opus; the session ran Opus 5.5. P5.5 merged before the gate: #78, `main`
  `941995b` (read from GitHub, the same commit as the user's local `main`); its PLAN row and the State are set to
  merged. The check runs of its PR (read from the GitHub API): 20 of 20 success; ios-simulator took 18 min 16 s. Plan agreed with the user (2026-12-26, "go"): one PR, no Python pipeline change (so no run of the
  local model).
- The gate: "piece lists after packing and repair E0 for the three golden cases and the `run_diff` option sets" (PLAN
  6, P5; 4.2.1 row "P5 packing"). Each pass was compared on Python's recorded input in P5.1-P5.5; now the whole of
  `optimize_brick_placement` and then `apply_accents` run chained in C++.
- Added (test-only, as Gates P3 and P4): `PackingChainFixture` (`packing_chain_fixture_test.cpp`): `pack_figure`, the
  stand's pieces placed as they are (the stand is P6: Python's pieces), `repair` (ties and the 1x1 clean-up, the
  retile box shifted by the stand), `anchor_floating`, `merge_neighbour_plates`, `swap_in_l_pieces`, then
  `apply_accents` on the model with its front. Robot, frog and bear start from the cells of their golden pack and take
  the stand's pieces from the tie_repair case `<model>_own`; compared with the recorded `optimize_brick_placement`
  output (pieces, grid, the whole stock) and the ledger after the stand. The 8 option sets of `run_diff.py` and
  `run_diff_extra.py` (private notes, step 7) are the new pack `parity_data/packing_chain/` (`packing_chain_fixtures.py`,
  8 cases, cases.json 305 lines; 453 960 bytes by `du -cb` with the arrays): the cells `optimize_brick_placement` got, only
  the settings that differ from `BuildOptions()`, the stand's pieces, the stand's layers of the grid where the layered
  base changed them, and the pieces after the accents (before the base fill, P6) with the ledgers. The writer checks
  that the figure plus the stand's pieces gives the ledger the passes start from, and that the model grid is exactly
  the cells of the pieces (so it is not stored; the C++ test checks its grid against its pieces). The option sets
  cover anchoring 1 and 2, merging, L pieces, an accent, a retile box, the layered and the rounded base with zones,
  prefer bricks, harmonize, strict hidden cells, no ties, no retile, and builds without a base. `--pdf` and `--debug`
  change nothing here. A build with a hand-built base (`base_layout.reimpose`, P6) is refused
  (`RefusesABuildWithAHandBuiltBase`).
- Result: 47 metric lines, all 0: the pieces as a set and in their order, for all 11 builds.
- Found: the test helper `write_stock_ledgers` wrote `l_used` empty (written in P2.2, before the C++ stock had L
  pieces); robot's ledger after the L pass showed it. Fixed (test helper only; no tolerance or test count changed in an
  existing check). The L ledger helpers of the P5.5 test moved to `packing_checks` (shared, same checks).
- Planted defects, 21: 14 caught (stand not placed, the layered stand's grid ignored, anchoring, merging, the L pass,
  the accents skipped, no fill cells, no visible cells, the grid after repair not kept, prefer bricks ignored,
  harmonize ignored, anchoring never splits bricks, hidden cells not any colour, figure boxes not shifted by the
  stand). Not caught, because they cannot act on these builds: repair run only with ties (no set has
  `--cleanup-small` without ties), the L skip box without the margin, hang_min 5 in the passes, retile reach 1, tie drop
  6 (these four checked in Python: same pieces), the retile box not shifted (its box covers the layers either way),
  no front (the accent note has no `{front_stud}`). The per-pass fixtures cover them.
- Evidence (cloud): ctest 687/687 with linux-gcc and linux-clang (Release, `-Werror`); clang-tidy 23 and clang-format
  23 on the new and changed files (clang compile database, `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`): 0 findings; Doxygen
  1.9.8 clean on `Doxyfile`, and with `EXTRACT_ANON_NSPACES = YES` on the new and changed test files (no parameter or
  return findings); gersemi; ruff, ruff format, mypy and vulture on the whole repo; source rules 0 findings;
  `make_stage_fixtures.py --check` up to date (every pack, 93 s); `test_cpp_packing_chain_fixtures.py` 5/5;
  `run_all.py` 96 of 97 (the local model is not in the cloud; the public goldens pass). Not run in the cloud: MSVC,
  macOS, Android, iOS, sanitizers, coverage (CI on the PR).
- No deviation, no tolerance change. New traps in CHECK_LESSONS.md ("Gate P5").
- Next step: P6 (Sonnet; its stability part is Opus), base and analysis.

## P6.1-P6.3 base, stand, packer, layout, ties, fill (2026-12-26, Sonnet 5.5): done, merged (#80, `main` `2e75898`)
- Plan agreed with the user (2026-12-26): P6.1 stand, P6.2 base_pieces + base_packer, P6.3 base_layout + base_ties +
  base_fill, all in one PR; later P6.4 stability (Opus), P6.5 build_order + owned_layers, Gate P6. Gate P5 is merged to
  `main` (the user's word; #79; the merge commit was not read).
- What was built: see the PLAN.md row P6.1-P6.3 and ARCHITECTURE.md ("Base (P6.1-P6.3)"). All integer or the same
  float formulas as Python: E0.
- Deviations from Python (none changes a result): `choose_base_margin` is left to P6.4 (it calls `stability_check`);
  the tip angle of the hand-built base is a `TipAngleFunction` the caller passes (the chain test refuses a hand-built
  base, as before); `load_layout` (CSV reader) is not ported, the options carry the parsed layout (P8.1);
  `round(angle, 3)` is done by printing `{:.3f}` and reading it back (same value as Python's correctly rounded
  `round`). Python quirk not copied: `Stock._by_size` / `_by_color` are built once, so `register_special_pieces` adds
  `have` keys that Python's `any_owned_colour` does not see; the C++ scan of `have` sees them. It differs only for a
  layout special plate whose key is not in `have` otherwise; no case of the three builds or the option sets has it.
- Result (cloud): `StandFixture` (golden robot / frog / bear `add_base` and 6 option sets with a stand),
  `BaseLayoutFixture` (3 cases: windows, fits nowhere, special note), `PackingChainFixture` now with the C++ stand:
  23 "P6 base" metric lines (stand pieces as a set and in order for 3 golden builds and 8 option sets, stand layers,
  base fill pieces and ledger after fill for the layered and the plates cases), all 0; the older P5 lines still 0.
  31 new unit tests (`base_packer_test`, `base_layout_test`, `python_set_test`). Fixtures: `base_layout` pack 76 lines;
  `packing_chain` pack 313 lines (was 305), both under the 4 100-line limit; no test, count or tolerance of an existing
  check changed.
- CPython hash: the set of `(area, colour, (w, d))` in `base_fill._bought_sizes` is sorted by `(-area, colour)` only, so
  equal keys keep the set's order. `numeric::python_tuple_hash_of_hashes` (new, with `PythonSet`) reproduces
  `hash((a, b, (c, d)))`, checked against CPython 3.13 values.
- Evidence (cloud): linux-gcc and linux-clang build with `-Werror`, parity and unit tests pass; clang-tidy 23.1.7 and
  clang-format 23.1.5 on every new and changed file: 0 findings; ruff, ruff format, mypy, vulture on the fixture tools
  and tests; source rules 0 findings (new `base_stand.cpp` and `base_tie_layer.cpp` keep files under 600 lines).
  Not run in the cloud: Doxygen (not installed there; every new function has `@param` / `@return`), MSVC, macOS,
  Android, iOS, sanitizers, coverage, the whole C++ suite (CI on the PR).
- Next step: P6.4 `stability` (Opus), then `choose_base_margin`, the hand-built base's tip angle and the chain test with
  a hand-built base.

## P6.4 stability (2026-12-26, Opus 5.5): done, PR open
- Previous step: P6.1-P6.3 merged (#80, `main` `2e75898`, the user's word and the clone's `main`); its PLAN row and the
  State are set to merged. Plan agreed with the user (2026-12-26); scope choice on a card: "All in one PR" (the qhull
  edge order is ported here, not split out).
- What was built: see the PLAN.md row P6.4 and ARCHITECTURE.md ("Support hull and stability check (P6.4)"). E0: the
  hull equations are bit for bit scipy's; tip angle and extra margin pass `atan2` / `tan` (relative error <= 1e-9,
  measured <= 2e-12).
- Done from P6.1-P6.3: `choose_base_margin` (`AutomaticMargin`), the real tip angle in `place_hand_built_base` and
  `place_stand` (they no longer take a `TipAngleFunction`; they pass `stability_tip_angle` to
  `choose_placement`), `PackingChainFixture` with a hand-built base (new option
  set `hand_built_base`: robot, 2 base layers, a 12 x 10 layout, L pieces; the test `RefusesABuildWithAHandBuiltBase`
  is removed because the refusal is gone). `l_pieces.stability_score` uses `analysis::single_stud_footings`.
- Test counts changed by the scope (the user's ask): `PackingChainFixture` has 9 option sets (was 8), and
  `tests/test_cpp_packing_chain_fixtures.py` `OPTION_SET_COUNT` 8 -> 9. No tolerance changed.
- Result (cloud): `StabilityFixture` 38 "P6 stability" lines; `StandFixture` 8 new "automatic base margin" lines
  (golden builds and the option sets with an automatic margin); `PackingChainFixture` 12 lines for the hand-built
  base; all 0. 9 new unit tests (`stability_test.cpp`). Fixtures: `stability` 396 lines (13.8 kB),
  `packing_chain` 351 lines (only the new case and offsets changed).
- Evidence (cloud): linux-gcc and linux-clang build, ctest 722/722 each; clang-tidy 23.1.7 and clang-format 23.1.5
  on every new and changed C++ file: 0 findings; gersemi; Doxygen 1.9.8 0 warnings; ruff, ruff format, mypy, vulture
  on the whole repo; source rules 0 findings; `make_stage_fixtures.py --check` up to date; pytest of the changed
  fixture tests and `test_stability.py` / `test_base_layout.py` pass. A cloud run of every C++ fixture test file with
  pytest-xdist shows trimesh errors that `main` shows too (cloud environment, not this step). Not run in the cloud:
  MSVC, macOS, Android, iOS, sanitizers, coverage (CI on the PR).
- Fixture regeneration on Linux also rewrites `mesh_edits`, `mesh_rotation`, `numeric` and `palette_matching`
  (the platform's libm digits); they were restored, the committed Windows packs stay.
- Licence: the qhull port is a modified copy of Qhull's logic; `cpp/src/analysis/qhull_COPYING.txt` holds Qhull's
  COPYING.txt and the notice of modification its conditions 3 and 4 ask for; each qhull file names it.
- Next step: P6.5 `build_order` + `owned_layers`. The printed stability report (text) comes with P8.

## State
- P0.1-P0.7 merged; Gate P0 passed. Docs PR "Gate P0 follow-ups" = #28.
- P1.1 (#30), P1.2 (#31), P1.3 (#34) merged, CI green. Gate P1 passed (2026-12-06). Gate P1 docs + P1.4 merged.
- P2.1 merged (#36, `main` `424aab4`). P2.2 merged (#37, `main` `520df92`).
- P2.3a (#38), P2.3b (#39), P2.3c (#40), module diagram docs (#41), P2.3d (#42, `main` `93c3a04`) merged, CI green.
- P2.4 merged (#43, CI green, 2026-12-12).
- Docs change `docs/cpp_port/CHECK_LESSONS.md` + this STATUS.md + CLAUDE.md pointers merged (#44, `main` `6208eaa`).
- Dependabot PRs #21, #23, #32, #33 closed (2026-12-06); `dependabot.yml` TODO and "update all dependencies" stay
  open (see Decisions 2026-12-06).
- P2.5a merged (#47, `main` `04789c1`, CI green).
- P2.5b merged (#48, `main` `7698991`, CI green 2026-12-19).
- Gate P2 passed (2026-12-19); its PR #55 (branch `cpp/gate-p2`: the gaussian metric fix, the CI parity report, the R3
  hash line, docs) is merged, CI green (2026-12-20).
- Dependabot (2026-12-20): #51 (tqdm), #52 (clang-tidy 23.1.7) and #53 (gersemi 0.30.0) merged; #49 (json, an untagged
  commit), #50 (mypy + ruff) and #54 (trimesh) closed, the last two for the planned "update all dependencies" step.
- Docs rule (2026-12-20): docs name the file that holds a pin instead of repeating the version (CHECK_LESSONS.md,
  "Docs"; ARCHITECTURE.md "Pinned versions").
- Plan item FX1 (user, 2026-12-21: too many test vector files; Sonnet, after Gate P3, before P4; PLAN.md section 6,
  "Fixture packing"): pack `parity_data` (937 files, 9.7 MB) into far fewer files for all phases and keep every case:
  done 2026-12-23 (46 files, section "FX1 fixture packing").
- New plan item CI1 (CI speed, Sonnet, any time after Gate P2; PLAN.md section 6): measure, then fix the biggest cost.
- P3.1a merged (#57, `main` `b0056c7`, C++ CI run 50672731147, green, 2026-12-20).
- P3.1b merged (#58, `main` `3f41a8f`, C++ CI run 50678112166, green, 2026-12-20); DEVIATIONS.md D2 and the PLAN 4.2.1
  P3 mesh row written 2026-12-21 (docs PR, Opus).
- P3.2 split (user 2026-12-21): P3.2a (trimesh's voxelising and fill) merged (#60, `main` `5e9e3c5`, C++ CI run
  50876844808, green, 2026-12-21); P3.2b (reconnect, downsampling, `voxelize_mesh`, hollow, surface) merged (#61,
  `main` `e0a81d2`, C++ CI run 50892599722, green, 2026-12-21).
- P3.3 (`thicken_thin`, `widen_joints`, `thicken_sheets`, `add_prop`, `drop_cells_in_boxes`, `ground_overhangs`) merged
  (#62, `main` `ddabf9e`, C++ CI run 51395558509, green, 2026-12-23); `fix_gaps_and_pinholes` moved to P4.3.
- Gate P3 passed (2026-12-23); its PR #63 (branch `cpp/gate-p3`: the chained golden voxel test, docs, and PLAN 2.3 / 2.5:
  no local Windows build unless it is a must, user 2026-12-23) is merged (`main` `d765768`, C++ CI run
  `51408249011`, result not checked: the user did not wait for it).
- FX1 done in the branch `cpp/fx1-fixture-packing` (2026-12-23): `parity_data` 937 -> 46 files, the same cases, values
  and metric lines. Merge and the PC recording are the user's.
- CI1 done (2026-12-24, PR #64, C++ CI run #115: 9 min 39 s; section "CI1 CI speed").
- P4.1a merged (#65, `main` `c2ce460`, 2026-12-24): module `itb::colours`, nanoflann v1.10.0 submodule, deviation D3
  (accepted 2026-12-24).
- P4.1b merged (#66, `main` `74a72d8`, 2026-12-24): face points, colour lookup, sampled RGB, fills;
  colour_sampling.py `colour_at` adds with `_sum_of_products` (user's decision).
- P4.2 merged (#67, `main` `ea036b1`, 2026-12-24): OpenCV k-means replica, palette matching, region growing,
  textured golden case, deviation D4, `PORTABLE_NUMERICS.md`; palette_matching.py changed (float64 power, stable
  argsort; user's decision).
- P4.3a merged (#68, `main` `e724a1a`, 2026-12-24): `open_gaps`, `fill_pinholes`, `join_corners`,
  `fix_gaps_and_pinholes` in `itb::colours`; no Python change.
- P4.3b merged (#69, `main` `c741d65`, 2026-12-25): `color_cleanup`, `trim_snap`, `surface_cleanup` in
  `itb::colours`; no Python change.
- P4.3c merged (#70, `main` `e95c1d4`, 2026-12-25): `fur_ovals`, `hand_edits`, `cape_carve`, `_finish_colours` in
  `itb::colours`; Python `band_index` in exact integers.
- Gate P4 passed (2026-12-25); its PR (branch `cpp/gate-p4`: the chained golden colour test, docs) is merged (#71, `main` `30d348e`).
- FX2 merged (#72, `main` `d78d014`, 2026-12-25; CI green on the user's word): the `cases.json` of 19 packs 104 396 ->
  21 622 lines, same values and metric lines (section "FX2 compact fixture JSON").
- P5.1 merged (#73, `main` `239dd2b`, 2026-12-25): `itb::packing` layer packer and the stock ledger
  (section "P5.1 layer packer").
- P5.2 merged (#74, `main` `9afdb65`, 2026-12-25): `Assembly`, its scores and issues, the contact graph analysis
  (new module `itb::analysis`), `RetileSetting` and the figure packing (section "P5.2 assembly, retile_setting and
  placement").
- P5.3 merged (#75, `main` `1ea5a0f`, 2026-12-25): `PythonSet`, `sample_tilings`, `colour_tiling`, `RetileJob`,
  `repair` without `cleanup_small` (section "P5.3 joint_retile and tie_repair").
- P5.4 merged (#76, `main` `c57dd27`, 2026-12-25): `anchor_floating`, `merge_plates`, `cleanup`, `repair` with
  `cleanup_small` (section "P5.4 anchor_floating, merge_plates and cleanup").
- Speed step merged (#77, `main` `96a8a49`, 2026-12-26, Sonnet 5.5): the fixture tool 96 s -> 46 s, the
  tie_repair fixture test 183 s -> about 50 s, the anchor_merge one 32 s -> about 12 s; same fixture bytes, same
  tests (section "Speed step").
- P5.5 merged (#78, `main` `941995b`, 2026-12-26): `l_pieces`, `accents`, `accent_merge`, the L ledger (section
  "P5.5 l_pieces, accents and accent_merge"). Every module of P5 is ported.
- Gate P5 passed (2026-12-26) in the branch `cpp/gate-p5`: the chained packing test, the packing_chain pack, docs
  (section "Gate P5 review").
- P6.1-P6.3 merged (#80, `main` `2e75898`, 2026-12-26): `itb::base` (section "P6.1-P6.3 base, stand, packer, layout,
  ties, fill").
- P6.4 merged (#81, `main` `11202fd`, 2026-12-26): `stability_check`, the qhull 2-D port, the automatic base margin,
  the hand-built base in the chain test (section "P6.4 stability").
- P6.5 merged (#82, `main` `89cdd89`, 2026-12-26): `build_order`, `hanging_groups`, `owned_layers` (section "P6.5
  build_order + owned_layers").
- Gate P6 passed (2026-12-26) in the branch `cpp/gate-p6`: `itb::pipeline::build_model`, the full build test, the
  stock report in `compare_builds.py`, docs (section "Gate P6 review"). Reel R4 after the gate (user).
- Reel R4 timing done (2026-12-27, Sonnet 5.5; docs only, section "Reel R4 speed"): the three golden builds take
  23.47 s in Python and 2.522 s in C++ (medians of 3 runs, user's PC, Release): 9.3 times faster. The user decided to
  merge the R4 reel into R5 (pictures from both sides are the visible proof); the numbers and the draft stay in
  `REEL_LOG.md`.
- P7.1 to P7.5 merged (#94 to #98, last `main` `3822cbd`, 2026-12-30): CSV writers, raster, views and maps, step
  pictures, instruction PDF (sections "P7.1" to "P7.5").
- Gate P7 passed (2026-12-30) in the branch `cpp/gate-p7`: the side-by-side review tool, the user's visual yes on the
  bear (section "Gate P7 review").
- Next: Reel R5 (user), then CL1 (Sonnet: FX3 and the clean-up list of PLAN.md "Clean-up before P8 (CL1)"),
  then P8.1 (Sonnet). Every step also updates the module diagram
  when it adds a module (PLAN 2.5 item 4).
- Small later cleanup: the case-writing loop of `gap_fix_fixtures.py`, `colour_cleanup_fixtures.py` and
  `hand_edit_fixtures.py` is the same: a shared helper would be refactor-only.
- For P4 (`denoise_voxel_colors`, if ever ported into the pipeline): float32 `np.hypot` of the uint8 Lab uses the
  platform's `hypotf`; check all 256^2 integer pairs on the PC first.
- For P3.2: the mesh is rotated and scaled by `itb::mesh::rotate_mesh` / `scale_mesh` (P3.1b); D2 sets its tolerance.
- For P5: `choices` must be called for every uncovered cell of a random draw, also with a single option (one `random()`
  each); the weights come from `power_three_halves`.
- Cloud sanitizers (2026-12-21): the cloud's clang has no ASan runtime, and with g++ 13 the P3.1b test
  `rotation_matrix_test.cpp` trips `-Warray-bounds` / `-Wstringop-overread` false positives under ASan; for a local
  run only, configure linux-sanitize with `-DCMAKE_CXX_COMPILER=g++ "-DCMAKE_CXX_FLAGS=-Wno-array-bounds
  -Wno-stringop-overread"` (CI's clang job is not affected).
- Small later cleanup: `voxelize.cpp` has its own `is_filled`, which `filled_cells.hpp` (P3.3) now covers: refactor-only.
- Small later cleanup: both device test runners have their own `run_command_in_console` (a shared helper would be a
  refactor-only change). `read_file_bytes` and the JSON file reader exist twice in `tests/parity` (model and options
  tests): a shared helper would also be refactor-only. `convolve.cpp` has its own `is_inside` / offset code that
  `offset_cell` (P2.3b) now covers: refactor-only too.
- CI choices: Windows job on `windows-2022` (`windows-latest` now has Visual Studio 2026, the preset needs 2022);
  `ubuntu-24.04`, `ubuntu-24.04-arm`; `macos-15-intel` (macOS 15 images unsupported from November 2027 at the latest),
  `macos-26-intel` (iOS). gcovr and Doxygen from apt. A stuck CI run: restart with an empty commit.
- Windows commands: only the must-haves (user, 2026-12-23; PLAN 2.3, 2.5 item 5): recording fixtures, `--check`,
  pre-commit, git. CI's `windows-msvc` job (Release + Debug) replaces the local build and tests. When a local build is
  a must (an MSVC failure), the presets live in `cpp/` (`cd cpp` before `cmake --preset windows-msvc`).
- Cloud sessions: package installs refused (account network setting), dl.google.com refused, git clone from GitHub
  works (public repo, read-only via `add_repo`; clone with `GIT_LFS_SKIP_SMUDGE=1 git clone --depth 1`, then
  `git submodule update --init --depth 1`), but the GitHub API of the repo (`gh api`) is not enabled unless `add_repo`
  grants it: the agent cannot read PRs or CI logs, so the user pastes errors. WebFetch of the public REST API
  (`api.github.com/repos/RinoReyns/image-to-bricks/actions/runs/<run>/jobs`) works without a login: job and step
  results and times (Gate P2); job logs need a login. Since Gate P2 the parity report is in each job's summary.
  `git ls-remote` / `git fetch` of `main` works, so the agent can see whether a PR was merged. The cloud has no gcovr, doxygen, gersemi: coverage is counted
  from raw gcov data (configure linux-coverage with `-DITB_GCOVR_EXECUTABLE=/bin/true`); vulture runs from a clone of its
  `v2.16` tag (`PYTHONPATH=<clone> python -m vulture`). linux-sanitize: configure with `-DCMAKE_CXX_COMPILER=g++` in the
  cloud. The cloud has no libc++ headers (clang builds use libstdc++). The cloud Python (3.13) has numpy (2.5.3, newer
  than the pin), scipy, opencv but no trimesh: `compare_builds.py`, `test_cpp_model_json.py`,
  `test_cpp_option_defaults.py` (with `support.stub_mesh_libraries()`) run, the stage recorder does not. Other
  libraries' sources (numpy, scipy, CPython) can be read with a sparse `git clone --filter=blob:none --sparse` of the
  pinned tag. `du` overstates many small fixture files (4 KB blocks): report sizes with `du -cb`.
- Remote device tools block any path containing `.github` or `.pre-commit-config.yaml`, also under `notes/`: use
  `notes/cpp_port/github/` and `notes/cpp_port/pre-commit-config.yaml`. They cannot run git: branch / commit commands
  go to the user; `.git/refs` can be read to see branch heads. Before editing a file on the PC, re-stage it (pre-commit
  may have changed it) and write with the mtime guard.
- Later small change: the "keep pip 26.0.1" note in CLAUDE.md is stale.

## CI1 CI speed (Sonnet 5.5, 2026-12-23)
- Measured before (C++ CI run #99 on `main`, P3.1b, job times from the run page; step times need a login): ios-simulator
  11 min 55 s, macos (Intel) 8 min 45 s, windows-msvc 7 min 19 s, ios-device 5 min 49 s, linux-tidy 5 min 0 s,
  android-x86_64 3 min 34 s, linux-gcc 3 min 36 s, linux-sanitize 3 min 19 s, linux-clang arm64 / x86_64 3 min 8 s /
  2 min 48 s, linux-coverage 2 min 7 s, android-arm64 1 min 23 s, parity fixtures 40 s, doxygen 19 s, format 15 s. The
  jobs run in parallel, so the wall time is the slowest job: the iOS simulator job.
- Changes (workflows in `notes/cpp_port/github/workflows/`, copied by the user): `cpp_ci.yml` gets a `changes` job; for a
  pull request the build, quality, Android and iOS jobs run only when `cpp/**`, `.gitmodules`, `.pre-commit-config.yaml`,
  `cpp_*.yml`, `requirements-dev.*` changed, the parity job only when its inputs changed (the push-path list of
  `cpp_ci.yml`, minus docs); every other event runs everything. `cpp-passed` needs `changes` and requires `success` of
  a selected job and `skipped` of the others, nothing else. `cpp_desktop.yml`: Release only (user, 2026-12-23: Debug on every
  platform is not needed; Debug stays in linux-coverage, GCC), `--parallel` on every build. ccache (Ninja builds: Linux, Android, sanitize, coverage; not macOS: the ccache-action's `brew install` built CMake
  from source there, 15 min, in the first run of PR #64;
  not tidy, not the Visual Studio generator). `cpp_ios.yml`: the simulator job configures with `-DCMAKE_OSX_ARCHITECTURES=x86_64` (user, 2026-12-24; the preset stays
  arm64 + x86_64, the arm64 sources are compiled by ios-device; run #114 had Build 7m 22s, Test 5m 40s, Complete job 1m 54s,
  Configure 1m 11s, total 16m 53s), `--parallel` on the build (a simulator boot while the build runs was tried and removed:
  Configure took 8 min 56 s in the first run of PR #64, probably CPU contention on the Intel runner). `ci.yml`
  (Python): a pull request that changes only docs, `*.md`, C++ sources / headers / CMake files skips every step after the
  path check; the job still reports.
- Not changed (user, 2026-12-23): iOS simulator and Android emulator stay on every pull request. No change to the
  parity checks, tolerances or what each platform tests.
- Known limits: ccache cannot cache a compile with two `-arch` flags, so the universal macOS and the iOS simulator
  builds (arm64 + x86_64) gain nothing from it; the Visual Studio generator ignores a compiler launcher (an Xcode
  launcher is unverified). Still open (changes presets): move windows-msvc to Ninja + sccache.
- After (C++ CI run #115 on PR #64, 2026-12-24, all CI1 changes in; job times from the run page): the whole run 9 min 39 s
  (PRs and `main` before: 17 to 23 min, e.g. #110 17 min 25 s, #111 22 min 34 s, #107 17 min 50 s). Jobs: macos Intel 9m 17s
  (6m 26s in #114; the Intel runners vary by minutes), ios-simulator 9m 16s (16m 53s in #114, x86_64 only), ios-device 7m 48s,
  linux-tidy 8m 26s, windows-msvc 2m 55s (7m 19s in #99), linux-coverage 3m 50s, android-x86_64 1m 51s, android-arm64 44s,
  linux-gcc / clang / arm64 31s / 36s / 39s (3m 36s / 2m 48s / 3m 8s in #99, ccache warm), linux-sanitize 48s, parity 31s,
  doxygen 23s, format 9s. The slowest jobs are now macos, the two iOS jobs and linux-tidy, all 8 to 9 min; the
  run waits for the slowest one. Left as it is: the iOS test step (5m 40s in #114), clang-tidy (no cache possible).
- Gate P5 merged to `main` (user, 2026-12-26; #79). P6.1-P6.3 done in the branch
  `cpp/p6-1-base-stand` (section "P6.1-P6.3 base, stand, packer, layout, ties, fill").

## P6.5 build_order + owned_layers (2026-12-26, Sonnet 5.5): done, merged (#82, `main` `89cdd89`)
- Previous step: P6.4 merged (#81, `main` `11202fd`, the user's word and the clone). Plan agreed with the user: one PR,
  one small pack naming committed inputs, phase "P6 build order" (PLAN 4.2.1), Gate P6 and the layer-name text not here.
- What was built: see the PLAN.md row P6.5 and ARCHITECTURE.md ("Build order and owned layers (P6.5)"). E0, no
  deviation. A piece is named by its index in the caller's list (Python uses `id(piece)`); sub-assemblies nest by value
  in `Build`, and the plan is made without recursion (a queue of builds to plan).
- Pack `parity_data/build_order/`: 21 cases (robot, frog, bear by name; the 9 option sets of the P5 chain by name; 9
  hand-built scenes), 467 lines, 67 kB, only the plan and the owned layers in columns. 258 metric lines, all 0.
- Small changes to existing code (no check changed): `itb::l_key` is public; `read_golden_final_model` in the parity
  helpers; `make_stage_fixtures.py` writes the new pack.
- Checks in the cloud: gcc and clang build with -Werror, ctest 741/741 on both (was 722: 18 unit tests, 1 parity test),
  clang-tidy 23 on every new and changed file clean (no NOLINT), Doxygen 1.9.8 0 warnings, ruff, mypy, vulture,
  `check_source_rules.py` (410 files, 0 findings), `make_stage_fixtures.py --check` up to date. Planted defects (20):
  18 caught, 2 cannot act (CHECK_LESSONS, P6.5); run on the code before the clang-tidy refactor, whose tests and
  fixtures did not change.
- Not run in the cloud: the local model (no Python pipeline change), MSVC, macOS, iOS, Android, sanitizers, coverage.
- Left out: `write_ownership_csv` (prints the layers' names; P7.1).

## Gate P6 review (2026-12-26, Opus 5.5): PASSED
- Model rule PLAN 2.6: every gate review is Opus; the session ran Opus 5.5. P6.5 merged before the gate (#82, `main`
  `89cdd89`: the user's word and the clone). Plan agreed with the user (2026-12-26, "yes"): one PR, no Python pipeline
  change (so no run of the local model), the layer-name text of `write_ownership_csv` stays in P7.1 (PLAN does not put it
  in the gate), Reel R4 after the gate (the user does it then; how is still open).
- The gate: "full model E0: `compare_builds.py` passes for robot, frog, bear (fingerprint, inventory, stock report)"
  (PLAN 6, P6). Gates P3 to P5 chained parts of `build_model` in test code; nothing in the library built a whole model
  yet. Added to the library (PLAN 3.1 already planned the folder `src/pipeline/`):
  - `itb::pipeline::build_model` (`build_model.hpp`, `BuildInput`): pipeline.py's `build_model` step by step, without
    the printed lines and the debug and colour images (P7.5). The mesh is turned only when a turn is set, as Python.
  - `itb::pipeline::optimize_brick_placement` (`placement.hpp`): placement.py's function; it lives above `packing` and
    `base` because it calls both (in `packing` it would close a new library cycle; FX3 is about the existing one).
  - `itb::colours::assign_voxel_colours` (`voxel_colours.hpp`): colour_sampling.py's `assign_voxel_colors`, including
    region growing for `--color-groups 0`, which the Gate P4 chain did not run.
  - `itb::base::fill_base_from_spare_pieces` (`base_fill.hpp`, `base_fill_model.cpp`): base_pieces.py's function.
- Test: `FullBuildFixture` (`full_build_fixture_test.cpp`) builds robot, frog and bear from their GLB file with the
  settings and stock of the recorded build and compares the model file it writes with the committed
  `parity_data/<case>/build_model.model.json` byte for byte (metric "lines differing"), and the stock ledger after the
  build with the recorded one (robot, frog). The C++ model file is also written to gtest's temporary folder. Python's
  `test_cpp_model_json.py` already checks that the committed files give the golden fingerprint and inventory; the new
  `tests/test_cpp_compare_builds.py` (4 tests) checks the stock report. So the byte-equal C++ file passes
  `compare_builds.py` as a whole; run directly on the three C++ files in the cloud: fingerprint, inventory and (robot,
  frog, `--stock`) stock report equal, exit 0.
- `compare_builds.py`: new `--stock FILE` (the build's `--stock`): the stock report counted from the final pieces as
  `cli.write_stock_report` does, compared with `<case>.expected_stock_report.csv`; a case without that file is a
  difference. The first differing line is found by one shared helper (the inventory message is unchanged).
- Result: 5 metric lines (phase "P6 model"), all 0. The three builds take 1.7 s together in C++ (linux-gcc Release); not
  the reel.
- Planted defects, 25: 19 caught (never turning the mesh, no `fix_gaps_and_pinholes`, no fill cells, never hollow, no
  automatic margin, fill cells not shifted by the margin, no front, no base fill, no stand, no repair, no anchoring, no
  merging, no L pieces, no fill cells for the repair, no base colour, no stand pieces packed, region growing instead of
  k-means, no trim rings, no clean-up rules). Not caught, because they cannot act on these builds: always turning (every
  golden build turns), the shape edits skipped (no golden build thickens or props), visible cells not cut to the shell
  (the shell keeps every surface cell), no smoothing (it changes 0 cells in all three, checked), no `--missing-rgb` fill
  (not used), hidden base layers off by one (frog's layered base sets them; robot has no fill colours). The chained
  tests of Gates P3 to P5 and the per-stage fixtures cover these steps; accents and the hand-built base are in the P5
  chain's option sets.
- Evidence (cloud): linux-gcc and linux-clang Release with `-Werror`, ctest 742/742 on both (was 741: 1 parity test);
  clang-tidy 23.1.7 on every new and changed C++ file (clang compile database, `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`): 0
  findings, no NOLINT; clang-format, gersemi; Doxygen 1.9.8 0 warnings on `Doxyfile` and with `EXTRACT_ANON_NSPACES =
  YES` on the new files; ruff, ruff format, mypy, vulture on the whole repo; `check_source_rules.py` 0 findings;
  `make_stage_fixtures.py --check` up to date (real recording: the cloud now has the pinned packages, trimesh
  included); `run_all.py` 98 of 99 (only the local model is missing; no Python pipeline change). Not run in the cloud:
  MSVC, macOS, Android, iOS, sanitizers, coverage (CI on the PR).
- No deviation, no fixture change, no tolerance or existing test changed. New traps in CHECK_LESSONS.md ("Gate P6").
- Left for later: the chain tests of Gates P3 to P5 keep their own copies of the colour and packing steps (test code;
  they compare the stages in between); a later refactor-only step could call the library functions instead.
- Next step: FX3 (Sonnet), then P7.

## Reel R4 speed (2026-12-27, Sonnet 5.5): timing done, reel merged into R5, docs only
- Plan agreed with the user ("go"): no code, test, fixture or tolerance change. Timing with what exists: C++ =
  `itb_parity_tests.exe --gtest_filter=FullBuildFixture.*` (Release, preset `windows-msvc`, robot, frog, bear from
  their GLB in one run); Python = `model_to_bricks.py` on the three settings of `golden_cases.json` without `--pdf`,
  with `--no-views`, a new `--outdir` per run. The PowerShell scripts that run them are in the user's git-ignored
  `private/reel_material/R4/` (`time_cpp.ps1`, `time_python.ps1`, `bear_pdf.ps1`): one-line `powershell -Command`
  versions failed in the user's shell (quoting), files do not.
- Result (user's PC, 3 runs per side): Python 25.58 s, 23.42 s, 23.47 s (median 23.47 s; per case robot 7.65, frog 8.19,
  bear 7.58 s); C++ 2.540 s, 2.522 s, 2.506 s wall (median 2.522 s; gtest 2516, 2500, 2489 ms). Factor 23.47 / 2.522 =
  9.3. The cloud measured 1.7 s for C++ (linux-gcc, Gate P6): another machine, not comparable.
- Honest scope: C++ is one process and builds up to the finished model plus the compare with the recorded model file,
  and writes no CSV, PDF or pictures (P7). Python is three processes and writes its files and console report. The
  factor is for "the three golden builds as they run today", not for the whole tool; P7 will lower it. Raw output:
  `private/reel_material/R4/timing_output.log`.
- Reel: a shot list, caption and cover were drafted in `REEL_LOG.md` (entry R4: side-by-side race of two real takes).
  The user found the race with file compares not interesting and not visible proof (a passing test and a byte
  compare show nothing to a viewer), and chose (2026-12-27) to merge R4 into R5 (Gate P7, first PDF made by C++): the
  same PDF pages from both sides plus the speed number, re-timed with the outputs on.
- Next step: FX3 (Sonnet), then P7.

## P7.1 CSV writers (2026-12-28, Sonnet 5.5): done, merged (#94, `main` `d084721`)
- Plan agreed with the user ("go"): one PR, E0, no Python pipeline change (so no run of the local model), no new fixture
  pack (FX2). Only change to the plan: instead of a small pack of edge cases, the unit tests carry the expected text of
  one scene as literals, written by the Python package (`export_inventory_csv`, `Stock.recount`, `Stock.write_report`,
  `write_ownership_csv`); smaller than any pack and every value comes from Python, not from the C++ output.
- What was built: PLAN.md row P7.1 and ARCHITECTURE.md "CSV writers (P7.1)": `itb::instructions` (`CsvText`,
  `inventory_csv_text`, `report_rows`, `stock_report_csv_text`, `buy_list_csv_text`, `ownership_csv_text`,
  `write_text_file`) and `itb::recount_stock` in `stock_ledger.hpp`. E0, no deviation.
- Fixtures: no new pack. Two new committed files in `tests/fixtures/public`, `robot.expected_buy_list.csv` (875 B) and
  `frog.expected_buy_list.csv` (436 B), made by Python's `Stock.write_report` from the committed model files (LF, as the
  other expected files); `tests/test_cpp_csv_writers_fixtures.py` (2 tests) keeps them equal to what Python writes. The
  seven expected files the C++ test reads join `TEST_DATA_FILE_NAMES` of `run_android_tests.py`.
- Checks in the cloud (a reduced build: core, the two analysis files the owned-layers CSV needs, `instructions`, the new
  tests, gcc 13 with the project's warnings as errors, Release; gtest 1.14 and nlohmann json 3.11 from the
  distribution): 16 unit tests pass; `CsvWritersFixture.*` 2 tests, phase "P7 CSV" 7 metric lines, all 0 (inventory of
  robot, frog, bear; stock report and buy list of robot, frog). Python: the 2 new tests, ruff. Reference
  check: the expected inventory and stock report files of robot, frog and bear are what the Python package writes now
  (CR LF removed).
- Planted defects, 27, all caught: line end LF, no quoting, quotes not doubled, one empty cell not quoted, base after
  figure, orientation not normalised, short side wrong, L piece not special, total off by one, no blank row, L rows
  before rectangles, sort reversed, height out of the sort key, "not owned" and "short" swapped, "unused" lost, spare
  and need negative, buy list with every row, bricks named plates, L footprint 1, wrong total, recount keeps the old
  ledger, recount drops the owned L pieces, buildable off by one, complete flipped, pieces without the ones to buy.
  Six are caught by the unit tests only (quoting, the single empty cell, recount keeping the ledger and the three
  owned-layers defects): no golden build quotes a cell or writes an owned-layers file. The first run found that the
  parity test could not see LF instead of CR LF (it compares after normalising); a byte check of the written file was
  added.
- Not run in the cloud: the whole ctest suite and the pinned tools (clang-tidy 23, clang-format 23, gersemi, Doxygen),
  MSVC, macOS, Android, iOS. clang-tidy 18 and clang-format 18 are clean on the new files. The user runs the checks on
  the PC (commands in the step's reply).
- Left out: the console lines of the report (`print(final.summary())`, `Exporting inventory CSV...`, P8.1); the layer
  names of the PDF (P7.4); `full_build_fixture_test.cpp` keeps its own line-diff helper (the new test compares bytes).

## P7.2 raster (2026-12-29, Sonnet 5.5): done, merged (#95, `main` `223c10c`)
- Plan agreed with the user ("yes"): one PR, E2, no Python pipeline change (so no run of the local model), no fixture
  pack (FX2). Two choices of the plan, both accepted: the font goes into git as one plain binary file, and only the simple
  primitives are compared pixel for pixel with Pillow (text and the round joints of wide lines have a tolerance).
- What was built: PLAN.md row P7.2 and ARCHITECTURE.md "Raster (P7.2)": `itb::instructions` `RgbImage`, `draw_rectangle`
  (`BoxStyle`), `draw_line`, `draw_polyline`, `fill_polygon`, `Font` (`measure` = `textbbox`, `draw`), `encode_png` /
  `write_png`, `write_binary_file`; the font `cpp/assets/fonts/DejaVuSans.ttf` (759 720 bytes, DejaVu 2.37 from the Debian
  package) with its licence file; `third_party/stb_drawing_implementation.cpp` = target `itb::stb_drawing` (stb_truetype
  and the memory-only PNG writer). Tests find the font through `ITB_FONT_DIR`; the Android presets name the device folder,
  `run_android_tests.py` pushes `cpp/assets/fonts` (new `find_font_dir`, 11 runner tests including the new one for a missing
  folder); the iOS simulator reads the Mac's own folder.
- How the rules were found: the rules of Pillow were fitted by trying the candidate rule against Pillow 13.0 on random
  cases until nothing differed (a throw-away script, not committed). Thin lines: Bresenham from the first end to the
  second, a tie steps the minor axis (0 of 520 random lines differ, ends swapped included). Wide lines: Pillow's
  four-corner polygon (0 of 980). Polygons: even-odd, corner counted once when the outline passes through the row, edges
  rounded half away from zero on the left and toward zero on the right, single precision (0 of 1500 isometric faces,
  diamonds, parallelograms and boxes; 88 % of 800 random polygons, 1.8 pixels per differing case). Rectangles: 0 of 653
  differ except a border wider than half the box (147 cases), where Pillow draws outside the box; the box is covered here.
  Closed wide polylines: width 3 identical (106), width 4 about 2.5 pixels per corner (the disc against Pillow's pie
  slice), width 2 five of 89 differ by one pixel. Text: the box (`textbbox`) is within 1 pixel for 60 text / size pairs
  (DejaVuSans, sizes 11 to 40, ASCII and accents, kerning "AV" included); Pillow's box ends at the advance rounded to
  the nearest pixel or at the ink, whichever is wider; the total coverage of "FRONT" at 22 pixels is within 10 % of
  Pillow's (a test; stb has no hinting, so single pixels differ).
- Checks in the cloud (a reduced build: the five new sources, the mesh texture decoder, gcc 13 and clang 18 with the
  project's warnings as errors, Release; gtest 1.14 from the distribution): 52 unit tests pass (`Rectangle` 5, `ThinLine`
  4, `WideLine` 3, `Polyline` 5, `Polygon` 5, `RgbImage` 7, `PixelPositionOf` 1, `Text` 14, `Font` 2, `PngWriter` 6). The
  expected pictures of the drawing tests are 13 texts of 12 x 9 pixels written by Pillow.
- Planted defects, 28, 27 caught: blend rounds down, blend swaps the colours, `contains` off by one, paste skips a row, line
  tie to the major axis, box one column short, box one row short at the picture edge, border one pixel too thick, fill lost
  when outlined, polygon edge rounding swapped (left and right), horizontal edges not painted, corner counted wrongly, last
  polygon row missing, wide line too thin on one side, joint disc too big, corners not rounded, upside-down box accepted,
  two corners accepted, baseline rounded down, no kerning, advance truncated, invalid UTF-8 accepted, box top starting at
  the baseline, coverage ignored, pen position off by one, PNG row stride wrong. One cannot act: the x step of a line with
  equal x ends is never used (the line is vertical). A text-mode file in `write_binary_file` changes nothing on Linux (the
  Windows build checks it).
- Other checks in the cloud: clang-tidy 23.1.7 and clang-format 23.1.5 (the pinned versions, from pip) clean on the new
  files (library and tests), Doxygen 1.9.8 with warnings as errors, gersemi 0.30.1 on the four CMake files, source rules,
  ruff 0.16.9 on the two Python files, the Android runner tests (11), the 52 unit tests also under ASan + UBSan (Debug).
- Not run in the cloud: the whole ctest suite and the whole tree's tidy / format / Doxygen runs (only the new and changed
  files), MSVC, macOS, Android, iOS. The user runs the checks on the PC (commands in the step's reply).
- Left out: Pillow's pie-slice joints and the apex pixel of thin polygons (documented differences), a rectangle border
  wider than half the box, text anchors other than "la", `ImageDraw.text` with a stroke or a multi-line text. The
  layer maps and views (P7.3) and the PDF (P7.4) use these functions; the font file is read there by path.

## P7.3 views and maps (2026-12-29, Sonnet 5.5): done, merged (#96, `main` `275697f`)
- Plan agreed with the user ("yes"): one PR, E2, no Python pipeline change (so no run of the local model), FX2 (no fixture
  pack). Pieces are named by their index in the caller's `std::vector<PlacedBrick>` (Python uses `id(piece)`).
- What was built: PLAN.md row P7.3 and ARCHITECTURE.md "Views and maps (P7.3)": `view_sides`, `piece_colours`, `elevation`,
  `iso_render`, `layer_map`, `layer_below`, `map_legend`, `build_maps` in `itb::instructions` (about 1800 lines of library
  code without comments), 49 new unit tests, one parity test and a picture-size fixture.
- Changes to P7.2 (found while drawing the maps, both reported in the PR): (1) `fill_polygon` left rows of a concave
  rectilinear shape unpainted: at the end of an edge that is followed by a horizontal edge Pillow counts the crossing
  twice, the old code once, so an L piece lost the row of its inward corner (rectilinear U shapes: 300 of 300 random cases
  wrong, now 0; L shapes 0 of 300; boxes, isometric parallelograms and diamonds stay 0 of 300; random polygons are the
  known 61 of 300 differing, unchanged: 64 before). Regression test `Polygon.TheRowOfAnInwardCornerIsFilledOnBothSidesOfItsHorizontalEdge`.
  (2) `Font::advance_width`: the unrounded advance of a text (Pillow's `getlength`); the legend wraps by `int(getlength)`,
  and `measure().right` is rounded differently. Test `Font.TheAdvanceWidthIsPillowsLengthWithinAFractionOfAPixel`
  (tolerance 0.3 pixel). 4 of 133 text / size pairs still differ by one pixel after the cut to whole pixels (3 %).
- How it was checked against Python: a throw-away driver drew the same random scenes with the C++ library and with
  Pillow 13.0 and compared pixels outside the text (not committed): elevation views 0 of ~700 differ, layer maps (hold
  marks, sub-assembly pieces, ghost layer, legend, front arrow) 0 of ~2200, polygons 0 of 1500. Isometric views: about 10 %
  of random small scenes differ in 1 to 30 edge pixels (4 % of them a corner one pixel off): `iso_render` projects the
  corners with the same formulas, but numpy's float64 `matmul` (BLAS) is not reproducible to the last bit, so a corner on a
  pixel border or two faces with the same depth can fall the other way. This is the E2 limit, not a bug (demonstrated by
  computing the corners with two summation orders in numpy).
- Expected pictures: small texts written by Pillow (DejaVu Sans) inside the unit tests (`picture_compare.hpp`: `.` white,
  `?` an ignored pixel next to text); no fixture file. The only committed fixture: `parity_data/views/robot_picture_sizes.txt`
  (51 lines, about 1.2 KB: the width and height of the four elevation views and the 45 layer maps of the golden robot,
  layer below hatched, legend on, one stud of margin), written by `cpp/tools/parity/view_fixtures.py` from the model file of
  the robot with the repository font (so every platform writes the same file); `tests/test_cpp_view_fixtures.py` 5/5;
  parity `ViewFixture.EveryPictureOfTheGoldenRobotHasTheSizePythonDrew`: all 51 sizes equal on the first run. The tool is
  not called by `make_stage_fixtures.py` (it needs no Python recording, only the committed model), so the check is
  `python cpp/tools/parity/view_fixtures.py --check`.
- Deviations, all documented in ARCHITECTURE.md: the title and the numbers of an elevation view are DejaVu Sans 10 px (Python
  draws them with Pillow's default font); an isometric view with piece ids but no outline colour draws no lines (Python
  would draw white ones); the isometric numbers above.
- Checks in the cloud (a reduced build of the library and the tests, `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
  -Wshadow -Werror`): 90 tests (89 unit + 1 parity) pass with gcc 13, clang 18 and gcc with ASan + UBSan; clang-tidy 23.1.7
  (pip) on all twelve library sources and their headers with absolute include paths (the header filter needs
  `/cpp/include/` in the path): clean; clang-format 23.1.5 on all files; Doxygen 1.9.8 with warnings as errors on
  `include src`: clean; source rules (69 files, none over 600 lines); ruff 0.16.9 on the two Python files; the tool and
  `test_cpp_view_fixtures.py` run with the staged Python modules.
- Planted defects, 18 tried, 18 caught: legend row 30 -> 31, map title row 40 -> 41, plate height 9 -> 8, iso left face
  shade, iso turn of the views, L label on the wrong side, hold outline width, new-piece outline width, grid line every 4
  studs, ghost dash length, ghost clear pad, hatch width, the polygon fix removed, figure left vector mirrored, ghost layer
  taken from the same layer, map region not clipped at 0, unknown colour off by one, and the ghost luminance threshold 200
  -> 210: that one passed at first (no colour between 200 and 210) and led to a new test row. Three header constants were
  first run without a rebuild and read as "not caught" (the reduced build script has no header dependencies): rerun with
  a full rebuild, caught.
- Not run in the cloud: the whole ctest suite and the whole tree's tidy / format / Doxygen runs (only the new and changed
  files), MSVC (the code uses no `std::array` iterator as a pointer and no `std::span::at`), macOS, Android, iOS, the
  Windows run of the fixture tool (`--check`). clang-tidy on the test files was run (CI tidies them too; only the magic
  number checks are off there) and is clean.
- Left out: the `fast_render` functions that need the whole pipeline (the step pictures and the scene builders of the
  PDF, P7.4), the `--debug` images (P7.5), the isometric views in the picture-size fixture (they need the model-to-scene
  builder, which comes with P7.4).

## P7.4 step pictures (2026-12-29, Opus 5.5): done, merged (#97, `main` `7a134c8`)
- Plan agreed with the user ("yes"): one PR, E0 for the scenes, file names and sizes, E2 for the pixels, no Python
  pipeline change (so no run of the local model), FX2 (no fixture pack). Changes to the plan (user, 2026-12-29): P7.4 is
  the step pictures, the PDF becomes P7.5, the `--debug` images (planned P7.5, "only if time allows") are dropped and
  listed as not ported.
- What was built: PLAN.md row P7.4 and ARCHITECTURE.md "Step pictures (P7.4)": `scene_cells.hpp` (the cells, colours and
  piece numbers of pieces, the float32 fade, the cut of a scene), `layer_names.hpp` (`layer_label`, `layer_name`),
  `step_pictures.hpp` (`build_layer_pictures`, `isometric_view_pictures`, `cumulative_layer_pictures`, `map_region`,
  `write_pictures`), `subassembly_pictures.hpp` (`footprint_region`, `inline_step_labels`, `step_title`,
  `subassembly_step_scene`, `subassembly_pictures`), about 600 lines of library code without comments; `DEFAULT_ISO_OUTLINE` added to
  `iso_render.hpp`. The pictures come back as (path, picture) pairs with Python's file names; the caller writes them.
- How it was checked against Python: a throw-away driver wrote every picture of robot, frog and bear with the C++ library
  (650 pictures) and the Python package wrote the same with the repository font; pixels were compared outside the text
  (Pillow's text pixels, found by drawing a second time with `ImageDraw.text` switched off, grown by 2 pixels): 0 of 650
  pictures differ, sizes all equal (276 isometric pictures, 374 maps). The isometric corner noise of P7.3 (numpy's BLAS)
  did not show in these scenes.
- Fixtures (FX2): no pack. One text file, `parity_data/views/robot_step_pictures.txt` (154 lines, 7.1 KB): per picture of
  the golden robot the path, width and height, and for the 66 isometric pictures the first 16 hex digits of the sha256 of
  the scene `iso_render` gets (only filled cells' colours and numbers). Written by `cpp/tools/parity/step_picture_fixtures.py`,
  which wraps `fast_render.iso_render` and `Image.save` while the package's own `generate_*` functions run;
  `tests/test_cpp_step_picture_fixtures.py` 5/5. Parity `StepPictureFixture.*` (2 tests): all 154 names and sizes and all
  66 scene digests equal on the first run.
- Unit tests: 30 new (`scene_cells_test`, `layer_names_test`, `step_pictures_test`, `subassembly_pictures_test`); the
  model of the sub-assembly tests is `tail_model(with_inner_nub=True)` of `tests/test_subassemblies.py` (a big
  sub-assembly with an inline one); every expected value was printed by the Python package.
- Found on the way: `tests/test_cpp_view_fixtures.py` (P7.3) had no `support.run_tests(globals())` line, so
  `run_all.py` ran none of its 5 tests; added (5/5 pass). `parity/picture_fixture.hpp` now holds the fixture reading of
  both picture tests (moved out of `view_fixture_test.cpp`); `view_fixtures.py` exports `load_model` and
  `use_repository_font` for the new tool.
- Planted defects, 26 tried, 25 caught, 1 cannot act: fade weights swapped, fade rounded instead of cut, base label off
  by one, layer name with total, piece numbers from 0, tall piece on one layer, sub-assembly in a layer early, step layer
  faded, map-region fallback margin, step view not cut to the model, 12 pixels per stud, view title not capitalised, two
  digits in file names, map margin 1, least span 8, span widened on one side, span not moved back into the grid, inline
  without nesting, pre-step letters from b, legend on small sub-assembly maps, view frame from the step, sub-assembly view
  from layer 0, no outline, sub-assembly pieces numbered in model order, step view without title. Two passed at first
  (the fallback margin and the missing outline: the golden builds never reach the fallback, and sizes and digests cannot
  see a line colour) and led to two new tests. The one that cannot act: the fade in `double` gives the same 256 values as
  numpy's float32 (checked in numpy).
- Checks in the cloud (the whole tree, `linux-gcc` and `linux-clang` presets, warnings as errors): ctest 900/900 with gcc
  13 and with clang 18; the new unit and parity tests under ASan + UBSan (`linux-sanitize`); clang-tidy 23.1.7 (pip) on
  the new and changed library and test sources (with the compile database of the clang preset, so the headers are
  checked): clean; clang-format 23.1.5; Doxygen 1.9.8 (`include src`, warnings as errors): clean; gersemi 0.30.1 on the
  three CMake files; ruff 0.16.9; mypy (whole project) and vulture: clean. MSVC traps checked by reading: no `std::array`
  iterator used as a pointer, no `std::span::at` (spans are read with `subspan(i, 1).front()`).
- Not run in the cloud: MSVC, macOS, Android, iOS, the Windows run of the fixture tools (`--check`). The new test reads
  only the committed model file and the repository font, both already pushed by `run_android_tests.py`.
- Left out: the PDF (P7.5: cover, parts tables, layer and sub-assembly pages, `describe_build_plan`), the console lines
  "Generating ..." (P8.1), `draw_voxel_scene` (matplotlib, `--debug`, not ported).
- Next step: P7.5, the PDF with libharu (Opus).

## P7.5 instruction PDF (2026-12-30, Opus 5.5): done, merged (#98, `main` `3822cbd`)
- Plan agreed with the user ("go"): one PR, libharu with its built-in Helvetica (the same widths as reportlab), the
  layout of reportlab ported so the pages match, checked with a structural dump and `pdftotext` (E2), FX2.
- Changes asked by the user on the way (2026-12-30): Python always draws its pictures with the repository's DejaVu Sans
  (no fallback to Arial or Pillow's font; the elevation views too, 10 px), both PDFs carry the same font credit, and the
  comparison skips nothing; the font moved from `cpp/assets/fonts` to `assets/fonts` at the repository root (CMake's
  `ITB_FONT_DIR`, `run_android_tests.py` and its test follow).
- What was built: ARCHITECTURE.md "Instruction PDF (P7.5)": submodules libharu v2.4.6 and zlib v1.4 (`itb::haru`,
  `itb::zlib`, our `hpdf_config.h`), the reportlab layout (`flowables`, `paragraph`, `pdf_fonts`, `page_flow`, private
  `table_layout` and `frag_words`), the pages (`parts_table`, `instruction_notes`, `layer_pages`, `subassembly_pages`,
  `instruction_pdf`) and `write_pdf` (`pdf_writer`), about 3000 lines in 14 sources. The PDF itself is written by the
  command line later (P8.1); `write_instruction_pdf` is the entry point.
- How it was checked against Python: a throw-away driver made the PDF of robot (with stock), frog (with stock) and bear
  (without) with the C++ library; the Python package made the same with the repository font. Page counts equal (73,
  157, 64); every text, picture, rectangle and line of every page equal record for record (4220, 7389 and 3289 records,
  position and size to 0.01 pt, font, colour, text); `pdftotext` text identical, word boxes within 7e-5 pt; `pdfimages`
  the same pictures in the same pixel sizes. The comparison found one real difference on the way: reportlab redraws a
  split table's grid as single line commands in another order (`_splitLineCmds`), now ported.
- Fixtures (FX2): one text file, `parity_data/views/instruction_pdf_pages.txt` (138 lines, 5 KB): per page of the robot
  and the bear the count and a 16-hex sha256 of each kind of record. Written by `cpp/tools/parity/pdf_page_fixtures.py`
  (reportlab's page code recorded while `save_outputs` runs, read by a small PDF operator interpreter);
  `tests/test_cpp_pdf_page_fixtures.py` 8/8; parity `PdfPageFixture.*` 2 tests.
- Unit tests: 23 new (`pdf_layout_test` 14, `instruction_pages_test` 9).
- clang-tidy: the first run found 52 `misc-no-recursion` findings (nested tables, kept-together lists, the sub-assembly
  pages calling each other, and the block types themselves holding blocks). Fixed without NOLINT: the block types no
  longer nest (`CellBlock`, `KeptBlock`, `BlockRow`), the sub-assembly pages are a stack of work; the PDFs of the three
  builds stayed byte-identical through the refactor.
- Checks in the cloud: ctest 925/925 with gcc 13 and with clang 18 (`linux-gcc`, `linux-clang`, warnings as errors);
  the new unit and parity tests under ASan + UBSan (`linux-sanitize`); clang-tidy 23.1.8 (`linux-tidy` build) on all new
  and changed library and test sources: clean (the untouched files show findings of the container's GCC 13 headers,
  CHECK_LESSONS.md); clang-format 23.1.8; Doxygen 1.9.8 (warnings as errors): clean; gersemi, source rules (526 files),
  ruff, ruff format, mypy (261 files), vulture: clean; the three fixture tools `--check`: up to date; `tests/run_all.py`
  106 of 107 files (the local golden file was missing for that run); `test_golden_builds.py` with the local case
  (copied from the PC for the run, then deleted): 9/9. MSVC traps checked by reading: no
  `std::array` iterator used as a pointer, no `std::span::at`.
- Not run in the cloud: MSVC, macOS, Android, iOS, the Windows run of the fixture tools (`--check`).
- Left out: writing the PDF from the command line and the console lines (P8.1).
- Next step: Gate P7 (Opus): the user reviews the pictures and the PDF side by side; Reel R5.

---

## Gate P7 review (2026-12-30, Opus 5.5): PASSED
- Model rule PLAN 2.6: every gate review is Opus; the session ran Opus 5.5. P7.5 merged before the gate (#98, `main`
  `3822cbd`, read from the clone and the user's `.git`). Plan agreed with the user ("go"): one PR, FX2 (nothing
  generated is committed), the review on the user's PC.
- The gate (PLAN.md, P7): CSVs E0; pictures and PDF E2; the user looks at the bear's pictures side by side (Python
  left, C++ right) and says yes; Reel R5.
- Why a program: the C++ command line comes with P8.1, and P7.1 to P7.5 tested each output on its own (from the
  committed model files). The gate needs one whole C++ build next to a whole Python build. `itb_golden_outputs`
  (`cpp/tests/gate/golden_outputs.cpp`, test code, built where the tests are built, not in Android or iOS builds)
  builds a golden case from its GLB file with the recorded settings and stock (as `FullBuildFixture`), then writes what
  `run_pipeline` writes in P7's scope with Python's file names: the inventory; with a stock the owned-layers CSV, stock
  report and buy list (counted from the final pieces); the layer maps, sub-assembly pictures, isometric views and step
  views under `layers/`; the flat views unless `--no-views`; the PDF with `--pdf`. Not written: the stability CSV, the
  model file, the run log and the `--debug` colour pictures (not P7). The recorded-build helpers (`fixture.cpp`,
  `golden_build.cpp`, `options_json.cpp`) moved into the static library `itb_golden_builds`, which the parity tests and
  the program share; the macros of the data folders come from the new CMake function `itb_add_test_data_folders`.
  ctest `itb_golden_outputs.WritesTheInstructionsOfTheBear` runs it for the bear (Linux, macOS, Windows).
- `cpp/tools/parity/side_by_side.py <case> --outdir <new folder>`: runs `model_to_bricks.py` with the case's arguments
  of `golden_cases.json` and the newest `itb_golden_outputs` under `cpp/build/*/tools`, then compares: CSV files byte
  for byte (E0); picture files by name and size (E2), differing pixels and SSIM for information; the PDF's page count
  and the text of every page (PDFium), every page rendered at 108 dpi. `side_by_side_pictures.py` draws one review
  picture per pair (Python, C++, differing pixels in red over the faded Python picture) and `index.html` (summary, then
  the PDF pages, then the pictures). Exit code 1 on any E0 / E2 difference. New dev pin `pypdfium2` (PDFium renders
  both PDFs the same way, so a page difference is the file's, not a viewer's); mypy treats it as untyped, and
  `skimage` joined `untyped_calls_exclude` for `structural_similarity`.
- Cloud results (linux-gcc Release, Python 3.12 with the pinned packages):

  | Case | CSV (E0) | Pictures (E2) | Pixel-identical | PDF (E2) | Python | C++ |
  |---|---|---|---|---|---|---|
  | bear | 1 identical | 145, same sizes | 5 | 64 pages, same text | 8.7 s | 2.8 s |
  | robot | 4 identical | 154, same sizes | 14 | no `--pdf` | 7.1 s | 1.7 s |
  | frog | 4 identical | 355, same sizes | 91 | no `--pdf` | 8.4 s | 3.9 s |

  The differing pixels are the letters (Pillow's FreeType against stb_truetype, as P7.2 to P7.4 found) and, in the PDF
  pages, the anti-aliased edges of table lines (at most 1.9 % of a page's pixels, SSIM >= 0.997); the bear's pictures
  inside the PDF are the same pixels. Times are one cloud run each, wall clock with process start; not the reel's
  numbers (R5 re-times on the PC).
- Tests: `tests/test_cpp_side_by_side.py` 15/15 (synthetic pictures, CSV files and a two-page PDF); ctest 926/926
  (linux-gcc; was 925).
- Checks (cloud): clang-tidy 23.1.8 by hand on `golden_outputs.cpp` (clang database, `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`):
  first run 5 findings (include of `OutputOptions`, an unchecked optional, two swappable `string_view` parameters, a
  34-line function, a trailing comma), fixed, then clean; the moved helpers are unchanged. clang-format 23.1.8, gersemi,
  ruff, ruff format, mypy, vulture, `check_source_rules.py`: clean. Built with clang 18 too. MSVC read through: no
  `std::span` index or `.at()`, no array iterator as a pointer, `string_view` to `path` only through `path(...)` /
  `operator/`.
- The user's Windows run (2026-12-30): `cmake --preset windows-msvc --fresh`, build, ctest, `run_all.py`,
  `make_stage_fixtures.py --check` and `side_by_side.py bear` finished ("finished"); the bear: CSV identical, 145
  pictures in both (5 identical to the pixel), 64 PDF pages, "equal at E0 / E2", Python 9.0 s, C++ 3.7 s (one run,
  MSVC Release). The user looked at `index.html` and said yes ("looks good"): Gate P7 passed.
- Not run in the cloud: MSVC, macOS, Android, iOS (CI on the PR).
- Clean-up scan (user's question, 2026-12-30): nothing dead in the library, but duplicates and the open FX3; the
  list (must / should / can) is PLAN.md "Clean-up before P8 (CL1)", one refactor-only step before P8.1 (user).
- Next: Reel R5 (user), then CL1 (Sonnet), then P8.1 (Sonnet).

## CL1 + FX3 clean-up before P8 (2026-12-30, Sonnet 5.5): one PR (the user's override of the CL1a / CL1b split)

**The library "cycle" (FX3).** There is no include cycle: no header or source of `core`, `numeric`, `analysis`, `mesh`,
`packing`, `colours`, `base`, `instructions` includes a module above it. The macOS warning came from the order of the
`DEPENDS` lists. CMake keeps the order of a list and puts what the listed libraries bring along after it, so
`itb::core itb::numeric` (alphabetical, `numeric` depends on `core`) gives `libcore.a libnumeric.a libcore.a`. Before:
the link lines of `itb_unit_tests` (analysis, core, numeric), `itb_parity_tests` (analysis, base, colours, core, mesh,
numeric, packing) and `itb_golden_outputs` (analysis, core) repeated a library (`build.ninja`, gcc); after: none.
- Library graph (`cmake --graphviz`, same edges before and after except three redundant ones): `core` -> json;
  `numeric` -> core; `mesh` -> numeric (+ cgltf, json, stb); `analysis` -> numeric, core; `packing` -> analysis,
  numeric, core; `base` -> packing, analysis, numeric, core; `colours` -> mesh, numeric, core (+ nanoflann);
  `instructions` -> analysis (+ stb_drawing, haru); `pipeline` -> base, colours, packing, mesh; `cli` -> mesh. Before,
  `instructions` and `pipeline` also listed `core`, and `itb_golden_builds` did not list `numeric`.
- Every `DEPENDS` list (modules, `itb_unit_tests`, `itb_parity_tests`, `itb_golden_builds`, `itb_golden_outputs`) is
  written dependents first; `src/CMakeLists.txt` adds the modules from the lowest up. New `itb_check_link_order`
  (`cmake/ItbModule.cmake`; called by `itb_add_module`, `itb_add_test` and the test libraries) fails the configure step
  for a list in the wrong order and for a listed library that an unlisted, brought-along one depends on (both planted
  and seen to fail). ARCHITECTURE.md "Library dependencies" has the diagram arrows and the table.

**CL1.** Refactor only; no output, metric line, fixture or tolerance changed.
- `golden_stock` moved to `itb_golden_builds` (`golden_build.hpp`); `full_build_fixture_test.cpp`, `golden_outputs.cpp`
  and `packing_chain_fixture_test.cpp` call it.
- New `parity/file_text.hpp` / `.cpp` (in `itb_golden_builds`): `read_text_file`, `read_json_file`, `split_lines`,
  `count_differing_lines`. Replaces `read_file_bytes` (`model_fixture_test`), the JSON reader of `options_fixture_test`,
  `read_bytes` (`csv_writers_fixture_test`), `read_text` (`picture_fixture`), the file reads of `stability`, `view`,
  `pdf_page` and `step_picture` tests (now `read_golden_final_model`), `lines_of` and `count_differing_lines`.
- Chain tests call the library: `colour_chain_fixture_test.cpp` lost its copies of `_trim_rings`, `_smooth_and_clean`
  and the ring helpers (`assign_voxel_colours`; `map_to_palette` is now public in `voxel_colours.hpp` so the stage
  `cluster_to_lego` is still compared); `packing_chain_fixture_test.cpp` lost its copies of `repair_ties`, `run_passes`,
  `finished_model` and `pass_context`: `optimize_brick_placement` is now `pack_figure_with_stand` +
  `finish_placement` (`pipeline/placement.hpp`), and the test checks the stand between the two. The voxel chain test
  already called library functions only.
- `voxelize.cpp` uses `is_filled` of `filled_cells.hpp`; `convolve.cpp` uses `offset_cell` (`WeightTap` holds a
  `CellOffset`).
- Python: `cpp/tools/parity/case_pack.py` (`CaseRecord`, `write_cases`) replaces the case-writing loop in 7 tools (the
  3 named in the plan and `shape_edit`, `colour_sampling`, `palette`, `surface_colour`: the same loop); `make_stage_fixtures.py
  --check` says the fixtures are up to date. `cpp/tools/console_command.py` holds the one `run_in_console` of both
  device runners.
- Left as it is, on purpose: `fixture.cpp` `read_file` (returns `std::vector<char>` for the blobs; the error text
  `"<file>: the file cannot be opened"` is tested), the unit tests' own small readers (the unit tests do not link the
  parity library), `carve_and_fix` in the colour chain test (4 lines; `colour_figure` in `build_model.cpp` also handles
  the prop and is private), and `voxel_grid_fixtures.py` (a new encoder per case, so its pack differs).
- Docs: STATUS.md 192 KB -> 18 KB and PLAN.md 157 KB -> 91 KB; the cut text is in `docs/cpp_port/archive/`
  (`STATUS_history.md`, with the old Status table notes as its Part 2), PLAN's Status table has one line per step.

## P8.1 + CL2: the program `itb` with every option (2026-12-31, Sonnet 5.5): one PR (the user's choice)

**Decision.** The user asked whether 89 options are too many. Their private Puss in Boots runs use nearly all of them
(`--paint`, `--paint-deep`, `--front-oval`, `--drop-box`, `--l-skip-box`, `--thicken-box`, `--thicken-sheet-box`,
`--accent`, `--boxes-for-studs`, `--base-layout`, `--trim-colors`, ...), so **no option is removed**. CL2 only groups the
help: Python `--help` and `itb --help` list the ~20 common options under "common options" and the rest under "expert
options". C++ has all of them, because the `run_diff` option sets of P8.2 need them.

**What was built.**
- Python: `--help` groups (`COMMON_OPTIONS`, `_OptionGroups`), `--base-seed` 0 .. 2^31 - 1 with a clear message,
  `tests/test_cli_options.py` (25).
- C++ module `itb::cli` (`cpp/apps/itb`, headers `cpp/include/itb/cli`): option table (`option_specs`), CLI11 glue
  (`option_parser`, private), argparse-checked values (`parsed_arguments`), the small languages (`spec_parsing`),
  `settings_from_arguments`, `run_command_line`, `read_settings`. CLI11 v2.7.2 is the submodule `cpp/third_party/CLI11`.
- Library parts it needed: `itb::core` (`find_colour_id`, `parse_whole_number` / `parse_decimal_number` with Python's
  rules, `read_file_text`, `scale_boxes`), `itb::base::load_layout` (`--base-layout`), `itb::mesh::format_box`,
  `itb::pipeline` (`shape_edit_log`, `write_outputs`, `run_build`; `build_model` takes a log sink).
- Tests: `cli_options.json` (generated by `cpp/tools/parity/cli_option_fixtures.py`, 8 KB: the option table, five
  command lines with the build options they set, ten wrong command lines with exit code and message), C++ parity
  test `CliOptionsParity` (also: the golden command lines give the options of the recorded builds), unit tests for
  number text, python text, layout file, shape-edit log lines, spec parsing, scale boxes, command line;
  ctest `itb_program.BuildsTheBearWithItsInstructions`. `itb_golden_outputs` and `cpp/tests/gate` are gone;
  `side_by_side.py` runs `itb`.

**Deviations from `model_to_bricks.py`** (all documented here): argparse abbreviations of long options are not
accepted; boxes must have exactly three parts `a:b,c:d,e:f` (Python also takes 1 or 2 slices); `--save-model` and
`--debug` are accepted and do nothing; `--save-model-json` is C++ only (writes `<name>_model.json`); `--base-margin abc`
gives a clear message (Python ends with a traceback); a `--base-layout` OS error has other words; an RGB channel outside
0 .. 255 is refused; the font comes from the folder compiled in as `ITB_FONT_DIR` (packaging is P10).

**Checks (cloud).** Before: ctest 926/926 gcc and clang; `run_all.py` all but the local-model test; `side_by_side.py`
bear, robot, frog equal at E0 / E2. After: ctest 987/987 on gcc and clang; `side_by_side.py` bear, robot, frog with `itb`
equal at E0 / E2 (bear 2.2 s C++ against 6.6 s Python); ruff, mypy on the new Python, source rules 0 findings. Not run
in the cloud (the user's decision: CI does it): clang-tidy, MSVC, macOS, Android, iOS builds.

## P8.2: Python and C++ builds compared (2026-12-31, Opus 5.5): one PR (the user's choice)

**Result.** `compare_builds.py --itb` builds the 4 golden cases (robot, frog, bear, textured robot) and the 9 option
sets of the diff scripts (`packing_chain_fixtures.OPTION_SETS`) with `model_to_bricks.py` and with `itb` and compares
pieces (fingerprint of the pickle and of the model file), every CSV file, the console logs, the picture files and the
PDF (page count and text): 13 of 13 equal. The user's priority: the bit-exact checks.

**What was built.**
- `itb` now prints every log line of Python (ARCHITECTURE.md, "Log comparison", lists the few exceptions) and writes
  the stability CSV and console report. Formatters: `itb/core/python_repr` (Python's `repr` of lists and dicts),
  `itb/colours/colour_log`, `itb/base/stand_log`, `itb/instructions/stability_report`,
  `itb/instructions/stock_summary`, `itb/pipeline/build_log` (rotating, scaling, voxels, shell, packing, tie repair with
  its phases and verdict, anchor, merge, L pieces); the library functions return or take the lines (`LogSink`).
- Two log bugs found and fixed: an accent's size was printed from the plate's orientation (1x2 vs 2x1), and `itb`
  printed a second "Done." at the end.
- Canonical fingerprint test (`cpp/tests/parity/canonical_fingerprint.*`, picosha2): robot, frog, bear against
  `cpp/tests/parity_data/golden/<case>.fingerprint.txt` (written by `canonical_fingerprint.py`; CI checks they are up
  to date). The files are inside `parity_data`, so `run_android_tests.py` pushes them and the iOS simulator reads them.
- `report.py --require cpp/tools/parity/required_metrics.txt` (written by `--write-required`): a run that prints fewer
  lines of a metric than listed fails ("Missing metrics"). The desktop jobs use it.
- The stock loading note is no longer text copied into `stock_fixture_test.cpp`: the log comparison checks it.
- CI: job `builds` in `cpp_parity.yml` (build `itb`, fingerprints up to date, `compare_builds.py --itb`, parity report,
  the builds as artifact `p8_builds` on failure).
- Python: `build_cases.py`, `build_outputs.py`, `log_compare.py`, `canonical_fingerprint.py`; tests
  `test_cpp_build_comparison.py` (9), `test_cpp_canonical_fingerprint.py` (2), `test_cpp_parity_report.py` (+4).

**Checks (cloud).** ctest 1009/1009 (linux-gcc); `compare_builds.py --itb` 13 of 13 equal; `report.py --require`
3002 metrics, 0 outside, 0 missing; `run_all.py` 110 of 111 (the local-model test needs the private files); ruff, mypy,
vulture, source rules, clang-format, gersemi clean; clang-tidy 23 clean on every changed C++ file. Not run in the cloud
(the user's decision: CI does it): MSVC, macOS, Android, iOS builds.

**Risks for CI.** `required_metrics.txt` was written from the linux-gcc run: a desktop preset that runs other tests
would report missing metrics. The `builds` job builds 13 cases with Python (a few minutes; timeout 30 min).

# Part 2: PLAN.md Status table, full notes of P0 to Gate P7

# C++ port: PLAN.md Status table, full notes of P0 to Gate P7 (archive)

_Moved out of the Status table of `PLAN.md` by CL1 (2026-12-30): the rows as they were, unchanged. `PLAN.md` keeps one
line per step. The longer story of a step is in `STATUS_history.md` and in git history._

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
| P7.1 | done | #94, `main` `d084721`; branch `cpp/p7-1-csv-writers` | Sonnet (Sonnet 5.5) | new module `itb::instructions` (`cpp/src/instructions`): `CsvText` (Python `csv.writer` rules: quote only when needed, CR LF, `""` for a row of one empty cell), `inventory_csv_text` (`export_inventory_csv`), `report_rows`, `stock_report_csv_text`, `buy_list_csv_text` (`Stock.rows` / `write_report`), `ownership_csv_text` (`write_ownership_csv`, the layer name comes in as a function; the PDF's names come with P7.4), `write_text_file` (binary, no line end changed); `itb::recount_stock` (`stock_ledger.hpp`, `Stock.recount`); E0, no deviation, no Python pipeline change; no new fixture pack (FX2): the three golden model files give the inventory (robot, frog, bear), the stock report and the buy list (robot, frog, public stock) and are compared with `tests/fixtures/public/<case>.expected_*.csv` after LF normalising, new committed files `robot.expected_buy_list.csv` (875 B) and `frog.expected_buy_list.csv` (436 B), written by Python's `Stock.write_report` and guarded by the new `tests/test_cpp_csv_writers_fixtures.py` (2 tests); phase "P7 CSV" 7 metric lines, all 0; the written files are also checked to keep CR LF; 16 unit tests, whose expected texts come from the Python package for one scene (13 pieces, base, L pieces, a colour outside the palette, a rectangle and an L piece of one size in the report); planted defects: 27, all caught (6 by the unit tests only: no golden build quotes a cell, writes an owned-layers file or reads a ledger twice); cloud: gcc 13 `-Werror` with the project's warnings, clang-tidy 18 and clang-format 18 clean on the new files (the pinned 23 not available), ruff, gtest 1.14 and nlohmann json 3.11 from the distribution; not run: the whole ctest suite, MSVC, macOS, Android, iOS, Doxygen (STATUS.md, P7.1) |
| P7.2 | done | #95, `main` `223c10c`; branch `cpp/p7-2-raster` | Sonnet (Sonnet 5.5) | `itb::instructions`: `RgbImage` (8-bit RGB, clipped drawing, `blend_pixel`, `paste`, `pixel_position_of` = Pillow's cut toward zero; `rgb_image.hpp`), `draw_rectangle` / `BoxStyle`, `draw_line` (thin: Bresenham with Pillow's tie rule; wide: Pillow's four-corner polygon), `draw_polyline` (round corners as a disc), `fill_polygon` (even-odd, Pillow's rounding, single-precision crossings) (`drawing.hpp`), `Font` / `TextBox` (`measure` = `textbbox`, `draw`; stb_truetype, UTF-8, kerning, `text.hpp`), `encode_png` / `write_png` (stb_image_write, `png_writer.hpp`), `write_binary_file`; new third-party target `itb::stb_drawing`; the font `cpp/assets/fonts/DejaVuSans.ttf` + its licence (the tests read it through `ITB_FONT_DIR`; the Android preset and `run_android_tests.py` put it on the device); E2, no deviation, no Python pipeline change; no fixture pack (FX2): the expected pictures are 13 small texts drawn by Pillow in `drawing_test.cpp`; throw-away fuzz against Pillow 13.0 (about 5000 random cases): thin and wide lines, the rectangles of the pictures, and the polygons of the isometric views and cell outlines (vertical / horizontal edges, 2:1 slopes): 0 differing; random polygons: 88 % identical (1.8 pixels per differing case); wide closed polylines: width 3 identical, width 4 differs by 2.5 pixels in the corners; text boxes within 1 pixel of Pillow's for 60 text / size pairs; unit tests 52 (gcc, clang, ASan + UBSan); planted defects: 28 tried, 27 caught, see STATUS.md; not run: MSVC, macOS, Android, iOS, the whole ctest suite (STATUS.md, P7.2) |
| P7.3 | done | #96, `main` `275697f`; branch `cpp/p7-3-views` | Sonnet (Sonnet 5.5) | `itb::instructions`: `view_sides` (`FigureSide`, `side_vector`, `figure_left_vector`, `screen_right_vector`, `diagonal_view_name`), `piece_colours` (`colour_rgb`, `hex_to_rgb`), `elevation` (`colour_cube`, `project_nearest`, `render_view`, `save_elevations`), `iso_render` (`iso_render` of a `VoxelScene`, `side_by_side`, `grid_2x2`), `layer_map` (frame, stud grid, FRONT arrow, rectangles, L pieces, hold marks, sub-assembly pieces, `layer_map`), `layer_below` (hatched ghost layer, dashed outlines), `map_legend`, `build_maps` (`BuildMapContext`, `shown_region`, `draw_build_layer_map`); pieces are named by their index in the caller's list (Python: `id(piece)`); E2, no Python pipeline change; changes to P7.2 (found by the L pieces of the maps): `fill_polygon` missed the rows of a concave corner next to a horizontal edge (an L piece: 300 of 300 random U shapes wrong, now 0 of 300), and `Font::advance_width` (the unrounded advance, Python's `getlength`, for the legend wrap); deviations: the title and numbers of an elevation view are DejaVu 10 px (Python: Pillow's default font), an iso view without an outline colour draws no line even with piece ids (Python: white), iso corners and depth ties can differ in the last bit of a float (numpy's BLAS matmul is not bit-reproducible; about 10 % of random small scenes differ in 1 to 30 edge pixels); fixtures (FX2): no pack, the expected pictures are small texts written by Pillow inside the unit tests, plus `parity_data/views/robot_picture_sizes.txt` (51 lines, 1.2 KB: the sizes of the four views and 45 layer maps of the golden robot; `cpp/tools/parity/view_fixtures.py`, `test_cpp_view_fixtures.py` 5/5, parity `ViewFixture.*`: all 51 sizes equal); throw-away fuzz against Pillow 13.0: elevation views 0 of 700 differ outside the text, layer maps (hold, sub-assembly, ghost layer, legend) 0 of 2200, polygons 0 of 1500 (L, U, diamonds, boxes); unit tests 49 new + 2 added to P7.2 files (90 with the parity test), gcc, clang, ASan + UBSan; planted defects 18 tried, 18 caught (one needed a new test row); clang-tidy 23.1.7 on the library and its headers, clang-format 23.1.5, Doxygen 1.9.8, source rules, ruff; not run: MSVC, macOS, Android, iOS, the whole ctest suite, the Windows recording (STATUS.md, P7.3) |
| P7.4 | done | #97, `main` `7a134c8`; branch `cpp/p7-4-step-pictures` | Opus (Opus 5.5) | step pictures (the PDF moved to P7.5, the `--debug` images dropped; user, 2026-12-29); `itb::instructions`: `all_pieces`, `cells_covered_by_pieces`, `cells_coloured_by_pieces`, `piece_numbers_by_cell` (numbers = position in the given list + 1), `faded_in_single_precision` (numpy's float32 fade), `faded_except_layer`, `cells_without_later_subassemblies`, `SceneCut` / `cut_shape` / `cut_cells` / `cut_scene` (`scene_cells.hpp`), `layer_label`, `layer_name` (`layer_names.hpp`), `NamedPicture`, `outlined_iso_view`, `map_region`, `build_layer_pictures`, `isometric_view_names`, `model_scene`, `isometric_view_pictures`, `cumulative_layer_scene`, `cumulative_layer_pictures`, `write_pictures` (`step_pictures.hpp`), `footprint_region`, `is_inline`, `inline_step_labels`, `step_title`, `subassembly_step_scene`, `subassembly_pictures` (`subassembly_pictures.hpp`); `DEFAULT_ISO_OUTLINE` in `iso_render.hpp`; E0 for file names, sizes and scenes, E2 for pixels, no deviation, no Python pipeline change; fixtures (FX2): no pack, one new text file `parity_data/views/robot_step_pictures.txt` (154 lines, 7.1 KB: path, width, height and for the 66 isometric pictures a 16-hex sha256 of the scene; `cpp/tools/parity/step_picture_fixtures.py`, `tests/test_cpp_step_picture_fixtures.py` 5/5), parity `StepPictureFixture.*` 2 tests, equal on the first run; throw-away pixel compare against Pillow (DejaVu): all 650 pictures of robot, frog and bear, 0 differ outside the text; unit tests 30 new (+ 2 parity); planted defects 26, 25 caught, 1 cannot act (float32 and double fades agree on all 256 values); `test_cpp_view_fixtures.py` got its missing runner (it ran no test since P7.3); ctest 900/900 gcc and clang, ASan + UBSan, clang-tidy 23.1.7 on the library and the tests, clang-format 23.1.5, Doxygen 1.9.8, gersemi, ruff, mypy; not run: MSVC, macOS, Android, iOS (STATUS.md, P7.4) |
| P7.5 | done | #98, `main` `3822cbd`; branch `cpp/p7-5-instruction-pdf` | Opus (Opus 5.5) | the instruction PDF with libharu v2.4.6 and zlib v1.4 (submodules, `itb::haru`, `itb::zlib`, libharu's own `hpdf_config.h` in `cpp/third_party/libharu_config`); `itb::instructions`: reportlab's layout ported (`flowables.hpp`: `Paragraph` / `ParagraphLayout` (`paragraph.hpp`, Helvetica metrics `pdf_fonts.hpp`), `Spacer`, `Table` (text cells, backgrounds, reportlab's line commands, split by rows with `_splitLineCmds`), `BlockRow`, `Picture`, `PageBreak`, `KeepTogether`; `lay_out_pages` = `SimpleDocTemplate` with one frame (`page_flow.hpp`); `PdfPage` items (`pdf_page.hpp`)), the pages (`parts_table.hpp`, `instruction_notes.hpp` incl. `describe_build_plan`, `layer_pages.hpp`, `subassembly_pages.hpp`, `instruction_pdf.hpp`: cover with the DejaVu Sans credit, parts list with Own / Buy, layer and sub-assembly pages, add-later and hold notes) and `write_pdf` (`pdf_writer.hpp`, libharu); Python change (user, 2026-12-30): every picture is drawn with the repository's DejaVu Sans (no fallback), the font moved to `assets/fonts` at the repository root, and the Python PDF carries the same credit; E2 met and more: page count, every text, line, box and picture of every page equal to reportlab's (coordinates to 0.01 pt) on robot (73 pages), frog (157) and bear (64), `pdftotext` text identical; fixtures (FX2): one text file `parity_data/views/instruction_pdf_pages.txt` (138 lines, 5 KB: per page the count and a 16-hex sha256 of each kind of record; `cpp/tools/parity/pdf_page_fixtures.py`, `tests/test_cpp_pdf_page_fixtures.py` 8/8), parity `PdfPageFixture.*` 2 tests; unit tests 23 new; no recursion (block types do not nest, sub-assembly pages use a work stack); checks in STATUS.md (P7.5) |
| Gate P7 | done | branch `cpp/gate-p7` | Opus (Opus 5.5) | user's visual yes on the bear (2026-12-30, "looks good"; Windows run: CSV identical, 145 pictures, 64 PDF pages, equal at E0 / E2); P7.1-P7.5 merged (#94-#98, `main` `3822cbd`); new test program `itb_golden_outputs` (`cpp/tests/gate`, `<build>/tools`, not in cross builds): a golden case built with `itb::pipeline::build_model`, then every file `run_pipeline` writes in P7's scope with Python's names (inventory, owned layers, stock report, buy list, layer maps, sub-assembly pictures, isometric, step and flat views, PDF); the recorded-build helpers became the library `itb_golden_builds` (shared with the parity tests); `cpp/tools/parity/side_by_side.py` (+ `side_by_side_pictures.py`) runs `model_to_bricks.py` and the program on one case and writes a new folder: both builds, one review picture per pair (Python left, C++ middle, differing pixels right), every PDF page rendered by PDFium (new dev pin `pypdfium2`), `summary.txt` and `index.html`; nothing committed (FX2); cloud results: CSVs E0 (bear 1, robot 4, frog 4 files identical), pictures E2 (same files and sizes: bear 145, robot 154, frog 355; differing pixels only in the text, stb_truetype vs FreeType), PDF E2 (bear 64 pages, same text on every page); `tests/test_cpp_side_by_side.py` 15/15; ctest 926/926; checks in STATUS.md (Gate P7); Reel R5 material in REEL_LOG.md |
| Gate P6 | done | branch `cpp/gate-p6` | Opus (Opus 5.5) | P6.5 merged before the gate (#82, `main` `89cdd89`, the user's word and the clone); new module `itb::pipeline` (`cpp/src/pipeline`): `build_model` (`build_model.hpp`, `BuildInput`; the steps of pipeline.py in its order: load, turn when a turn is set, scale, voxelise, shape edits, colours of the solid grid, the prop's colour, the cape gap, `fix_gaps_and_pinholes`, hollowing, the stand with the automatic margin, packing, front, accents, base fill) and `optimize_brick_placement` (`placement.hpp`; above `packing` and `base`, which it calls both); `assign_voxel_colours` (`itb::colours`, `voxel_colours.hpp`, with region growing for `--color-groups 0`); `fill_base_from_spare_pieces` (`itb::base`, `base_fill.hpp`); new parity test `FullBuildFixture` (`full_build_fixture_test.cpp`): robot, frog, bear built from their GLB file with the recorded settings and stock, the model file byte for byte the committed `build_model.model.json`, and the stock after the build; phase "P6 model" 5 metric lines, all 0; `compare_builds.py --stock` compares the stock report too (new `tests/test_cpp_compare_builds.py`, 4 tests), and gives fingerprint, inventory and stock report equal on the three C++ model files; planted defects 25, 19 caught, 6 cannot act on the goldens; no fixture change, no Python pipeline change; Reel R4 after the gate (user); STATUS.md, "Gate P6 review" |

## Gate P8 review (2026-12-31, Opus 5.5): PASSED, with P8.3, one PR (the user's override of the separate steps)

- Model rule PLAN 2.6: the gate review is Opus; the session ran Opus 5.5. P8.2 merged before the gate (#102, `main`
  `6a29871`, read from `git log` of a fresh clone). Plan agreed with the user ("go"): P8.3 and the gate in one PR,
  nothing generated is committed (FX2), the user's PC runs no command of the session.
- The gate (PLAN.md, P8): every case E0 (pictures and PDF E2), logs equal except the listed exceptions, the canonical
  fingerprint test green on Windows, Linux, macOS, Android and iOS; the macOS arm64 desktop job on again; Reel R7.
- Every case E0 (cloud, linux-gcc Release, Python 3.13 with the pinned packages): `compare_builds.py --itb` built the 4
  golden cases and the 9 option sets with `model_to_bricks.py` and `itb`: 13 of 13 equal, 65 metric lines, each 0
  (pieces, CSV files, logs, picture files, PDF page count and text). The pixels of the pictures and PDF pages are E2,
  reviewed by the user at Gate P7 (`side_by_side.py`); nothing that draws them changed since.
- Log exceptions: `log_compare.py` skips exactly the lines that ARCHITECTURE.md "Build comparison and log comparison"
  lists (the command line, tqdm's colouring bar, "saved colour debug", the six `--debug` verification lines, a tie
  repair phase's time, the output folder and the model file's extension); nothing else differs.
- Fingerprints: `canonical_fingerprint.py --check` up to date; ctest 1009/1009 (linux-gcc), robot, frog and bear
  "P8 fingerprint" 0; `report.py --require` 3002 metrics, 0 outside, 0 missing. On the five platforms: the CI run of
  this PR (desktop Windows, Linux x86_64 and arm64, macOS x86_64; Android x86_64 emulator; iOS simulator), result in
  the line below.
- CI of PR #103 (user's screenshot, 2026-12-31): windows-msvc, linux-gcc, linux-clang, linux-clang arm64,
  macos-15-intel, quality, android and ios green (iOS: user's report, 2026-12-31). Gate P8 passed.
- macOS arm64: `macos-arm64` (`macos-latest`, preset `macos`, `-DCMAKE_OSX_ARCHITECTURES=arm64`) was put back into
  `cpp_desktop.yml`; GitHub cancelled the job ("not acquired by Runner of type hosted even after multiple attempts",
  "capacity constraints" for macOS arm64). **Decision (user, 2026-12-31): off again**; the gate counts macOS on
  x86_64. arm64 stays covered by `ubuntu-24.04-arm` (tests) and `ios-device` (compile); only Apple's libc++ on arm64 is
  untested. The comment in `cpp_desktop.yml` says how to turn it on.
- P8.3 (`cpp/tools/parity/benchmark.py`, `process_measure.py`; ARCHITECTURE.md "Benchmark (P8.3)"): 5 runs per case
  and side, taking turns, median wall clock with process start, highest peak memory (resident on Linux and macOS;
  on Windows committed, of the largest process of the tree, because a venv's `python.exe` is a launcher; the user's
  first Windows run measured only the launcher and the test caught it). Cloud (4 cores,
  linux-gcc Release, not the reel's numbers):

  | Case | Python s | C++ s | Speed-up | Python MB | C++ MB |
  |---|---|---|---|---|---|
  | robot | 5.54 | 1.66 | 3.3x | 287 | 164 |
  | frog | 5.97 | 3.31 | 1.8x | 332 | 164 |
  | bear | 8.08 | 2.23 | 3.6x | 327 | 164 |
  | bear, 16 studs | 19.32 | 4.94 | 3.9x | 491 | 319 |

  Both are information (PLAN.md 4.2.1): the bear's 3.6x is below the 5x target and the 16-stud bear's 319 MB is within
  the 500 MB mobile budget. Not in CI (runner times are noisy).
- Tests: `tests/test_cpp_benchmark.py` 7/7 (the timed cases, median and peak, metric lines read by `report.py`, the
  peak memory of a child that fills 200 MB, the command line); `test_cpp_build_comparison.py` 9/9,
  `test_cpp_parity_report.py` 16/16, `test_cpp_canonical_fingerprint.py` 2/2.
- Checks (cloud): ruff, ruff format, mypy (also `--platform win32` and `darwin` on `process_measure.py`), vulture
  clean. No C++ changed. Not run in the cloud (the user's decision: CI does it): MSVC, macOS, Android, iOS builds.
- Next: Reel R7 (user, same bear on five platforms), then P9.1.

## P9.1 C API (2026-12-31, Sonnet 5.5)

- Gate P8 is done: #103 merged, `main` `9e0d751` (read from `git log` of a fresh clone); the Status table now has the
  merge commit.
- `cpp/include/itb/capi/itb_capi.h` (plain C): `itb_build(glb_path, options_json, outdir)` returns the report JSON
  `{"pieces", "layers", "files", "warnings"}` or NULL, and `itb_last_error()`. Returned strings belong to the library and
  stay valid until the thread's next call (no free function). Module `itb::capi` in `cpp/apps/capi` next to `itb_cli`.
- Options: the JSON keys are the option names of the command line (dashes optional); `option_words` turns them into
  command-line words using `option_specs()` (flag, value, list, optional value, pair) and `run_command_line` reads
  them, so there is no second option list and the messages for a wrong value are the command line's.
- `run_build` returns `RunSummary` (pieces, plate layers) and `CommandResult` carries it; nothing printed or written
  changed (ctest 1029 of 1029 in the cloud, 20 new tests).
- User's request: the C API also runs Python. The shared library `itb_capi` (desktop only) and
  `cpp/tools/itb_capi.py` (ctypes); `tests/test_cpp_capi.py` is skipped when the library is not built.
  `CMAKE_POSITION_INDEPENDENT_CODE` is ON so that static modules link into the shared library.
- PLAN.md got a last step, P11 Python removal (user's request), not started.
- Checks (cloud): clang-tidy and clang-format 23.1.8 clean on the changed files, ruff, mypy, vulture, source rules.
  Not run in the cloud: MSVC, macOS, Android, iOS (CI). Windows: the DLL exports through `__declspec(dllexport)`
  (`ITB_CAPI_SHARED`), untested until CI.
- Next: P9.2 Android (Sonnet), done below.

## P9.2 Android library and test app (2027-01-01, Sonnet 5.5)

- Gate P8 and P9.1 are done: #104 merged, `main` `8bc3f24` (read from `git log` of a fresh clone); the Status table has
  them.
- Layout first: the user approved the mock-up of the three screens (ARCHITECTURE.md, "Android app"); the app loads any
  GLB and has robot / frog / bear as bundled samples (user's change to the first mock-up).
- `cpp/platforms/android` (Gradle 9.9.4, AGP 9.5.3, Kotlin 2.5.0, compileSdk 37.2, minSdk 28, NDK r30):
  - `library`: CMake through `externalNativeBuild` (`itb_android.so` = `itb::capi` + `itb_jni.cpp`), Kotlin
    `ImageToBricks.build(context, glbFile, outDir, options)`, `BuildResult`, `ModelFingerprint`, `ImageToBricksException`.
  - `app`: one Compose screen (model card, samples, options, Build, result with counts, first layer map, Open PDF).
  - Bundled files are copied from the repository at build time (`copySampleModels`, `copyGoldenFingerprints`, the font):
    nothing is committed twice, no fixture was added.
- New C++-only option `--font-dir DIR` (5 new tests): the font of the pictures was read from a path that CMake compiled
  in, which an Android app cannot know. The library copies the bundled DejaVu font to the files folder and passes it.
- Tests: 23 Kotlin unit tests (JVM) pass in the cloud; the C++ tests `CommandLine.*`, `CApi.*`, `CliOptionsParity.*`
  pass (linux-gcc). Instrumentation tests (`RobotFingerprintTest`, `ImageToBricksErrorTest`) run on the CI emulator
  only: the cloud has no KVM. The robot options of the test were run through the desktop C API with the test's own
  algorithm: same fingerprint as `golden/robot.fingerprint.txt` (9ee53672...).
- `check_source_rules.py` skips `.cxx`, `.gradle` and the Gradle `build` folders of the Android project (new test).
- Both ABIs (arm64-v8a, x86_64) compile and the debug APK and test APKs assemble in the cloud.
- CI: `cpp_android.yml` rebuilt as one Gradle build per ABI (C++ compiled once: library, app and the C++ test programs,
  `-Pitb.buildTests=true`; emulator: C++ tests through `run_android_tests.py --build-dir`, then `connectedCheck`), `security.yml`
  (CodeQL c-cpp / python (java-kotlin fails without a build: "no source code seen"), dependency review on pull requests, pip-audit (on since the pillow and filelock bump, see "Dependency bump"); weekly), Dependabot `gradle`.
  The workflow files are copied from the private folder (user's rule).
- Found by the first CI run of the PR and fixed: `OptionsJson.kt` had not been copied; `itb_capi_shared` on Windows wrote
  its import library `itb_capi.lib` over the static module of the same name (P9.1, LNK2019 in the unit tests; now
  `ARCHIVE_OUTPUT_NAME itb_capi_import`); `BuildReport` tests shared one temp folder and raced under parallel CTest
  (P9.1); libharu's Clang warning is switched off for that third-party target only.
- Not run in the cloud: instrumentation tests, clang-tidy 23, MSVC, macOS, iOS (CI).
- Next: P9.3 iOS (Sonnet), done below.

## Dependency bump after P9.2 (2027-01-01)
- pillow 12.3.0 -> 13.0.0 and dev-only filelock 4.2.12 -> 4.3.0 (`requirements.in/.txt`, `requirements-dev.txt`,
  `lock/images_to_model/requirements-gpu.txt`), mypy 2.4.1 -> 2.5.0, ruff 0.17.6 -> 0.17.8 (`requirements-dev.in/.txt`;
  `.pre-commit-config.yaml` and `pyproject.toml` hold no versions).
- Golden builds re-frozen with Python 3.12 (`--update-golden`): only `"pillow"` in the four `*.expected_environment.json`
  files changed; pieces, inventories and stock reports are byte-identical. The C++ parity fixtures are recorded from the
  same pipeline and did not change (the whole suite and the stale-fixture tests pass).
- mypy 2.5.0 reported four `no-any-return` findings (scipy / numpy results); fixed with typed local variables, no rule
  disabled. ruff check and ruff format: clean.
- pip-audit: the bump clears the pillow and filelock findings. One new pillow 13.0.0 advisory has no fixed release:
  GHSA-rr9w-vmjp-9cg9 (ImageMath divide / modulo by -1 crashes; the project never uses ImageMath). `security.yml` passes
  `--ignore-vuln GHSA-rr9w-vmjp-9cg9`; remove it when a fixed pillow is out.
- Open: Dependabot lists 157 alerts (user, 2027-01-01). The list needs the repository's security tab; the agent could
  not read it. Next step: the user exports or pastes it and the alerts are sorted by package (most are probably the
  Python packages of the GPU lock files and the Gradle / npm trees).

## P9.3 iOS package and test app (2027-01-01, Sonnet 5.5)

- P9.2 (#105) and P9.2b (#110) are done and merged (`main` `37a13a4`, read from `git log` of a fresh clone); the Status
  table says so.
- Layout first: the user approved the mock-up of the screens (ARCHITECTURE.md, "iOS package and app").
- `cpp/platforms/ios`:
  - `ImageToBricks`: the Swift package (tools 5.9, iOS 16.3). `ImageToBricks.build(glbFile:outDir:options:fontDirectory:)`
    runs the C API on a thread with a 64 MB stack, one build at a time; `OptionValue` (literals) and `optionsToJson`,
    `BuildResult`, `ModelFingerprint` (CryptoKit). `ItbCapi.xcframework` is a binary target, not in git.
  - `App`: SwiftUI app from `project.yml` (XcodeGen): `MainView` with `StartView`, `RunningView`, `ResultView`; robot, frog
    and bear GLB and the font are copied from the repository into the bundle by Xcode, nothing is committed twice.
- `cpp/tools/build_ios_packages.py` builds the target `itb_capi` of both presets (own build trees, tests off), merges the
  static libraries of the build with `xcrun libtool -static` and packs the two results with `xcodebuild -create-xcframework`
  (headers and the module map `ItbCapi`). No CMake change: a CMake custom target could not name the library folder, see
  CHECK_LESSONS.
- Tests: XCTest of the package (options JSON, fingerprint, `runBuild` on a fake C interface, the robot fingerprint
  against `golden/robot.fingerprint.txt`, a missing model) and of the app (`BuildSettings`); 12 Python tests for the
  script (`tests/test_cpp_ios_packages.py`).
- CI: `cpp_ios.yml` job `swift` (Intel runner, simulator half x86_64 only): XCFramework, package tests, app build and tests.
- PLAN clean-up (user's request): section 3.2 (CrossPlatformVstHost) dropped and 3.3 / 3.4 renumbered with their
  references; section 8 lost the k-means / EDT row (settled by `DEVIATIONS.md`) and the `std::format` row (iOS 16.3).
- First CI run (simulator, x86_64): the robot fingerprint test passed on iOS; one options test compared JSON text with
  `0.05` (Foundation writes `0.050000000000000003`), fixed in the test.
- Not run in the cloud: Swift, Xcode and XcodeGen are Mac-only, so everything Swift was written without a compiler; the
  first CI run of the PR is the first build. Run in the cloud: the script's Python tests, ruff, mypy, vulture, gersemi,
  `check_source_rules.py`.
- CI green, merged (#111, `main` `cd1079d`).
- Next: P9.4 (user: Android phone over USB; the steps go into ARCHITECTURE.md), then Gate P9.

## P9.2c Android app look (2027-01-01, Sonnet 5.5)

- P9.3 is merged (#111, `main` `cd1079d`). P9.4 ran on a Nothing Phone (2): robot 1.8 s, 392 pieces, 46 layers; the
  steps are in ARCHITECTURE.md ("Android app on a real phone"). The user's four findings from that run, plus a request
  for help text next to the options, make this step (one PR, separate from the iOS work).
- Layout first: the user approved the mock-up (start, result in 3D, result flat with a warning); the brick colour
  editor they suggested is for later.
- Library: `BuildResult.isometricViews` and `flatViews` (`AngleView`: label, file, picture style and the border to cut
  off). The app no longer sets `no-views`; the flat views come from `save_elevations`, the drawn ones were always written.
- App: `BrickTheme` (dark, yellow / teal), `BrickTitle`, `ChoiceRow` (one choice row for samples, 3D / Flat and the angle),
  options with a help line and a new Stand switch (`base` 2 plates; with it the three samples build without the
  stability warning: robot 424, frog 589, bear 624 pieces), `WarningText` (the text of the log line; the base warning
  names the switch, not `--base`), counts in equal columns.
- App icon (user's idea): an adaptive icon, a corgi whose right half is built of bricks, on teal, as vector drawables (`ic_launcher_foreground`,
  `_monochrome` for the themed icon of Android 13+), no PNG files; the built APK contains it.
- Tests: Kotlin unit tests 32 of 32 (`AngleViewTest`, `WarningTextTest`, `BuildSettingsTest` extended); a new
  instrumentation test for the views. Not run in the cloud: the instrumentation tests and the screens (no emulator with
  KVM here); the APK and the test APKs were built. The pictures of the mock-up are real `itb` output of the robot.
- Next: P9.4 for the bear (reel R6), Gate P9.

## Gate P9 review (2027-01-01, Opus 5.5): PASSED

- Model rule PLAN 2.6: the gate review is Opus. The thread started on Sonnet 5.5, stopped before any change, and the
  user switched it to Opus 5.5 ("Opus it is"). Every P9 step is merged: P9.1 #104, P9.2 #105, P9.2b #110, P9.3 #111,
  P9.2c #112 (`main` `444cce9`, read from `git log` of a fresh clone); P9.4 is the user's run.
- The gate (PLAN.md, P9), each criterion against the repository and CI:
  - Both test apps build in CI: met. `cpp_android.yml` runs `assembleDebug assembleDebugAndroidTest` (and the Kotlin
    unit tests) for arm64-v8a and x86_64; `cpp_ios.yml` job `swift` builds the XCFramework, the Swift package and the
    app from `project.yml` (`build_ios_packages.py test-package`, `test-app`). Both are in the `needs` of `cpp-passed`.
  - Instrumentation / XCTest green: met. Android x86_64 runs `connectedCheck` on the emulator
    (`RobotFingerprintTest`: the robot's canonical fingerprint equals `golden/robot.fingerprint.txt`, the PDF and the
    four drawn and four flat views are written; `ImageToBricksErrorTest`). iOS runs the package XCTest
    (`RobotFingerprintTests` against the same golden file, a missing model) and the app's tests on the simulator. CI of
    #111 green (iOS first run, robot fingerprint passed) and of #112 green (user's word, 2027-01-01, "CI passed, code
    merged"). The run ids were not read: this session has no GitHub account linked.
  - The user ran one build on a real Android phone: met. Nothing Phone (2), 2027-01-01, robot 1.8 s, 392 pieces, 46
    layers; the steps are in ARCHITECTURE.md "Android app on a real phone".
- Not part of the gate, still open: Reel R6 (the bear on the phone, user); no iPhone (simulator only, decision
  2026-12-05); macOS arm64 desktop job off (decision 2026-12-31, P10.1); the brick colour editor in the app (later).
- Docs only: PLAN Status table (P9.2c done, rows P9.4, Gate P9, P10), STATUS (this section, open items; the sections
  from Gate P8 to P9.2c moved to `archive/STATUS_history.md` unchanged), CHECK_LESSONS ("Gate P9"). No code, no
  fixture, so no test was run.
- Next: P10 Finish (Sonnet; P10.1 macOS arm64 on a local Mac by the user), then Gate P10 (Opus). Reel R6 any time.

## P10 Finish (2027-01-01, Sonnet 5.5)

- Docs and headers only; no fixture, no test changed, so no test was run here (CI runs the C++ suite on the PR).
- README "C++ version" (short) and `docs/BUILD_CPP.md` (one section per platform, user's request 2027-01-02): build with the presets, run `itb` (bear command), tests and parity tools, the C API from Python,
  the Android and iOS test apps (how to build, install and run them).
- ARCHITECTURE.md final: module diagram now shows the C API and the apps; new "Data flow" and "Parity levels"
  (E0 / E1 / E2 and D1-D4); stale lines fixed (`itb` sentence, Android row); CLI11 and stb added to the pinned versions.
- `THIRD_PARTY_NOTICES.md`: CLI11, stb, nanoflann added (licence files read at the pinned tags); new table "Ported
  algorithms" (Qhull, OpenCV, SciPy, NumPy, CPython, trimesh).
- Licence headers (user's choice: ported files only): 33 files of `cpp/src` start with `SPDX-License-Identifier:
  GPL-3.0-or-later` and "Ported from <origin> (<licence>)". `check_source_rules.py`: 609 files, 0 findings.
- `licenses/`: the full licence texts of the ported origins and the header-only libraries (user's "go", 2027-01-01), read at the
  pinned versions. Not done: bundling them into the Android and iOS apps (a small later step).
- macOS configure warnings (user, 2027-01-02): googletest does not know `AppleClang`; `cpp/cmake/ItbThirdParty.cmake` presets its
  flag variables empty on AppleClang. `hpdf_image_png.c` (empty without libpng; ranlib said "has no symbols") is
  left out of the libharu sources. Not run here (no Mac, no submodules): CI's macOS job checks the configure output.
- P10.1 first Mac run (user, 2027-01-02): `ctest` green, `report.py --require`: 3002 metrics, 0 outside tolerance, 0 missing.
  `compare_builds.py --itb`: pieces, CSV files, pictures and PDFs equal in all 13 cases; only the log differed: Python
  printed three numpy `RuntimeWarning`s (divide by zero / overflow / invalid value in matmul, `fast_render.py`), spurious
  flags of Apple Accelerate on finite numbers. `fast_render.py` now runs that product under `np.errstate`; no value
  changes (golden builds identical: 4 of 4 here; the local-model test fails in the cloud as before).
- CI: `cpp-passed` needs `changes, desktop, quality, android, ios, parity`: every C++ workflow is in it.
- CLAUDE.md: C++ layout, commands, checks.
- **P10.1 done (user, 2027-01-02, Mac with arm64, `macos` preset, branch `cpp/p10-finish-2`):** `ctest` 100 % of 1032 tests
  passed (18.7 s); `report.py --require` 3002 metrics, 0 outside tolerance, 0 missing; `compare_builds.py --itb`: 13 builds
  compared: equal (pieces, CSV files, log, pictures, PDF; 0 differing in every case). The configure and build print no
  warning. The arm64 CI job stays off for lack of runners; repeat this run after a toolchain update and before a release.
- Open: Reel R6; the open items above. Next: Gate P10 (Opus).
