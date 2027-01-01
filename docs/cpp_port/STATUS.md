# C++ port: status (image-to-bricks)

_Started 2026-12-03. Plans in the repo: `docs/cpp_port/PLAN.md` (brick step, Part A), `docs/cpp_port/MODEL_PLAN.md`
(pictures -> model, Part B). Reel material: `docs/cpp_port/REEL_LOG.md`. Traps the checks found (clang-tidy 23, MSVC,
libc++, Doxygen, vulture, ...) and how to avoid them: `docs/cpp_port/CHECK_LESSONS.md` (one list for every step; the
step sections below only say which step found what). Private notes of the port (machines, privacy check): the
git-ignored `private/project_docs/cpp_port_status_private.md` on the user's PC. Until 2026-12-12 this file was the
claude.ai Project doc `claude/cpp-port-status.md`; it lives here now (CLAUDE.md: no Project docs)._

_CL1 (2026-12-30) moved the per-step logs of P0 to Gate P7, and Gate P8 (2026-12-31) those of Gate P7 to P8.2, to
`docs/cpp_port/archive/STATUS_history.md`; this file keeps
the decisions that still bind, the open items and the latest gate review. A step adds its own section at the end and
the next gate or clean-up step archives it._

## Decisions (2026-12-03)
- Part A: port the brick step (model_to_bricks, ~13,000 lines of Python) to C++20 in `cpp/`.
  Targets: Windows, Linux, macOS, Android, iOS; CMake presets; CI patterned on CrossPlatformVstHost, with its weak
  spots fixed (broken `!${ANDROID_BUILD}` condition, no -Wall, clang-tidy disabled). Warnings are errors, strict
  clang-tidy, files <= 600 lines, coverage >= 90 %.
- C++ headers use include guards named after the path (`itb/core/consts.hpp` -> `ITB_CORE_CONSTS_HPP`), not
  `#pragma once` (user's choice: standard C++; clang-tidy 23 `portability-avoid-pragma-once` stays on).
- Workflow: one short branch + one small PR per step (`cpp/<step>-<topic>`, about 400 changed code lines at most),
  pushed and squash-merged by the user when CI is green; the agent never pushes. Platforms join CI one PR at a time.
  P0 = 7 PRs: skeleton + desktop build, format/lint config, desktop CI, quality CI, Android, iOS, GLB thin slice.
- Fixes after a push: give a new commit + normal push (squash merge folds it), not amend + force-push (in P0.4 that
  collided with GitHub's "Update branch" merge commit and led to a conflict).
- Linux testing (user's decision 2026-12-03): GitHub CI covers Linux; use the Linux machine only for GPU jobs and for
  checks CI does not run (also speed measurements or failures specific to that machine). In PLAN.md 2.3 / 2.5.
- Python CI without macOS (user's decision 2026-12-03: GitHub's macOS runners were too often not available for the
  Python 3.12 job). `ci.yml` runs Ubuntu and Windows only.
- Required checks on `main`: the user already requires the Python `checks (...)` jobs (do not import
  `notes/cpp_port/main_ruleset.json`). For C++ the one required check is `cpp-passed` (added by P0.4); every new C++
  workflow goes into its `needs`.
- Model per step is a HARD requirement (PLAN.md 2.6): the agent checks its own model first and stops if it is not the
  required one. Sonnet: setup / CI / plain ports (P0, P1, most of P2/P3/P7/P9/P10, MODEL_PLAN M3, M8). Opus: exact
  numeric replicas, packing, PDF, gate reviews, deviations, MODEL_PLAN M0-M2, M4-M7, M9. Only the user can override.
- Part A parity: stage fixtures from the real Python pipeline, plus golden fingerprints (robot / frog / bear), plus
  cross-platform identity. Default tolerance: identical. Pictures and the PDF: same content, not same pixels. A
  deviation needs the user's yes; fallback limits: pieces <= 1 %, cell IoU >= 0.99, colours >= 99 %.
- Part B: rewrite exactly our TRELLIS.2 step (same weights, fixed configuration, shape only) in our own C++ on the
  ggml engine (CPU, CUDA, Metal, Vulkan, Adreno OpenCL, later Hexagon / Neural Engine). Slow path: inventory ->
  reference recorder + noise floor -> clean PyTorch reference (standard ops only, sparse conv as gather / matmul /
  scatter) -> C++ on CPU fp32 -> GPU backends -> precision ladder (fp16, q8, q4) -> phones (Nothing Phone (3) first).
  Tolerances per level in MODEL_PLAN.md section 3 (e.g. module cosine >= 0.9999 on CPU fp32, mesh F@2 % >= 0.98 vs the
  original, LEGO-grid IoU >= 0.97, bricks within 3 %). Fallbacks: GPU server (optionally with quantised transformer
  weights), TripoSR.
- Android emulator (MODEL_PLAN 2.1): CPU + Vulkan (SwiftShader) correctness tests in CI with the tiny model, plus a
  memory-limited emulator (8 GB like Phone (2)); real phones only for speed, heat, OpenCL, Hexagon, real weights.
- M0.4: Hexagon NPU probe on Phone (3) and Phone (2) (ggml Hexagon backend is experimental, v73-v81, mainly
  transformer ops, ~3.5 GB per NPU session; Phone (2) likely v69 = unsupported; unsigned process domains may be
  refused). Decides whether M9 can use the NPU.
- Note: the "TRELLIS.2-4B-GGUF" repo on Hugging Face is only an fp16 safetensors copy, not a quantized model.
- Estimates: Part A 4-6 weeks; Part B M0-M8 about 3-4 months (M9 NPU optional).
- Open: DINOv3 licence for shipping weights in apps (checked at M0.3), real app vs test apps.

## Decisions (2026-12-04)
- C++ desktop CI: `macos-latest` (arm64) is commented out (GitHub macOS arm64 runner shortage), replaced meanwhile by
  `ubuntu-24.04-arm` with `linux-clang`; `macos-15-intel` stays. Turn it back on at the latest for gate P8.

## Decisions (2026-12-05)
- iOS deployment target 16.3, not 15.0 (user's yes): `std::format` needs floating-point `std::to_chars`, which
  Apple's libc++ has from iOS 16.3. No {fmt}, no code change.
- iOS CI on `macos-26-intel`, Xcode 26.6 (user's yes; arm64 runners still often never start; Xcode 27 is arm64-only
  preview there). If CI is not enough, a manual run on a local Mac is an option (private notes).
- No iPhone, and none planned: iOS is tested in the simulator only; no app signing. Written into PLAN.md (scope,
  P9.4, Gate P9, R6, risks), MODEL_PLAN.md (M8.2, M9) and ARCHITECTURE.md.
- Public repo: keep personal information out of tracked files (user's wish).
- cgltf (user's yes): pin the newest release v1.15 (MIT) although it has published CVEs (integer overflows in
  `cgltf_validate()`, out-of-bounds accesses in `cgltf_accessor_unpack_floats()`; no fixed release, no fix seen on
  master). Never call those two; own overflow-safe checks; sparse accessors rejected. Look for a newer release
  before P3.1 / P4 read more data with it.
- Reels R1 and R2 skipped (user's decision).
- P1.1: the recorded fixtures in `cpp/tests/parity_data` are committed (about 7 MB, mostly mesh arrays). New check
  exception (user's yes): `trailing-whitespace` and `end-of-file-fixer` skip `cpp/tests/parity_data/*.bin`; the
  latter had taken raw arrays for text and appended a newline. In PLAN.md 5.6.

## Decisions (2026-12-06)
- P1.3: gcovr runs with `--exclude-throw-branches` (user's yes; PLAN.md 5.6). Reason: exception edges of nlohmann/json,
  `std::format` and container calls drowned the branch count (cloud, raw gcov: 65.5 % with, 79.6 % without them).
  Thresholds unchanged (90 % lines, 75 % branches).
- P1.3: the option `--save-model-json` of `itb` waits for P8.1: nothing in `itb` builds a model before P6. The model
  file (JSON text) is written / read by `itb::model_to_json_text` / `parse_model_json_text`.
- CI uses a newer clang-tidy (23) than the cloud (18), plus MSVC, libc++ and Doxygen: what only CI found in P1.2 to
  P2.4 is collected in `docs/cpp_port/CHECK_LESSONS.md` (since 2026-12-12).
- Dependabot (user's decision 2026-12-06): the four open PRs were closed for now: #33 cgltf and #32 json (submodule
  bumps to plain commits; the pins are release tags on purpose), #23 numpy 2.2.6 -> 2.5.5 and #21 pillow 12.3.0 ->
  13.0.0 (major bumps, Python CI 11/15). Dependabot reopens closed PRs unless told `@dependabot ignore this
  dependency` / `ignore this major version`. TODO: change `.github/dependabot.yml` so it ignores `cpp/third_party/*`
  submodules (needs the current file from the user; the new file goes to `notes/cpp_port/github/`).
- LATER, user's wish: at some point update ALL dependencies in one planned step (numpy, pillow, the other Python
  packages in the `requirements*.in` files, the submodules cgltf / nlohmann-json / googletest, pinned clang tools and
  CI actions): check release notes, run the whole test suite and the parity gates, one small PR per group. Not
  before Gate P1; best between two gates, when nothing else is in flight. cgltf keeps the CVE rule above.
- P1.4 goes into the Gate P1 docs PR (branch `cpp/gate-p1`), not a PR of its own: user's override of the
  one-PR-per-step rule (PLAN.md 2.2), 2026-12-06, because the docs PR was not merged yet. The PR title and text
  cover both.
- P2.1 choices (Sonnet 5.5, no user decision needed, say if you want them changed): `options.hpp` is header only (no
  `.cpp`: nothing to compile); the Python `Accent` of `options.py` is `AccentOption` in C++ (`itb::Accent` is the placed
  accent of the model); `scale_boxes` (`--boxes-for-studs`) moves to P8.1; defaults other than 0 / 1 / false are named
  `DEFAULT_...` constants; the reader / writer of the options JSON is test code (`tests/parity/options_json.*`), not
  part of the library, until a step needs it in `itb`.
- Metric line (P2.1, in ARCHITECTURE.md "Parity metrics"): `PARITY|<phase>|<case>|<what>|<metric>|<value>|<tolerance>`,
  value at most tolerance passes, tolerance `info` = report only. Every later parity test prints its metrics with
  `print_metric_line` (`tests/parity/metric.hpp`); `report.py <build folder>` makes `parity_report.md` from
  `Testing/Temporary/LastTest.log` (exit 0 / 1 / 2).
- Progress estimate (user asked 2026-12-06 evening): Part A about 18 % by planned effort (~8 of ~44 days: P0, P1,
  P2.1, P2.2), about 5 % of the Python lines; Part B 0 %. Calendar pace so far about 2x the plan (4 days for ~8
  planned); not extrapolated: P2.3-P2.5 exact numerics, k-means (P4.2), packing (P5) and the PDF (P7) are the hard
  parts. Re-check the 4-6 week estimate after Gate P2.

## Decisions (2026-12-07)
- README section "C++ version" (build / run on every platform): stays in P10 as planned (user's choice; no earlier
  docs PR for it).
- Module diagram (user liked the block diagram of what exists): a Mermaid `flowchart` at the top of ARCHITECTURE.md
  "Modules" (Python reference -> parity tools -> fixtures; C++ library with core / mesh / numeric; itb command, unit
  tests, parity tests; CI platforms). New rule PLAN.md 2.5 item 4: every step updates ARCHITECTURE.md (its module's
  section, and the diagram + table when a module, a test program or a platform is added / removed / renamed); P10 says
  "modules and their diagram". Merged as #41.
- Progress estimate (user asked 2026-12-07 evening): Part A about 20 % by planned effort (~8.6 of ~44 days: P0, P1,
  P2.1, P2.2, P2.3a-c), about 5-6 % of the Python lines; Part B 0 %. About 3,000 lines of C++ in src / include, 3,700
  in tests.

## Decisions (2026-12-08 / 2026-12-12, P2.4)
- Randomness in the package stays for the port (user, 2026-12-08): `joint_retile` samples random tilings (seed 7) and
  `stand` draws wave phases of base zones (`--base-seed`); both are deterministic through their seeds. Replacing them by
  fixed rules would change Python's results and the goldens; if ever wanted, it is a Python step before P5, not part of
  the port.
- `power_three_halves` (Python's `area ** 1.5` as `sqrt(area^3)`) added in P2.4, not P5 (user's choice).
- `--base-seed` range (user, 2026-12-08): limit it in Python to 0 .. 2^31 - 1 with a clear message (today numpy fails
  only outside 0 .. 2^32 - 1, and C++ `BaseOptions::zone_seed` is an `int`); C++ gets the same check. In PLAN.md P8.1.
- New check exception (user's yes, PLAN.md 5.6): `NOLINTNEXTLINE(readability-identifier-naming)` on `result_type` of
  the seed sequence in `python_random.cpp` (the name the standard requires). The alternative, dropping `result_type`,
  works on all three standard libraries but is formally undefined behaviour.
- No claude.ai Project docs (user, 2026-12-12): every doc lives on disk, public ones in the repo (this file,
  `docs/TEST_SUITE_AND_REFACTOR_FINDINGS.md`), private ones in the git-ignored `private/project_docs/` (index:
  its README.md); CLAUDE.md says so.
- Check lessons in one place (user, 2026-12-12): `docs/cpp_port/CHECK_LESSONS.md` collects every trap the checks found
  since P1 (taken out of the step sections of this doc); CLAUDE.md points to it; PLAN.md 2.5 item 7: a step whose PR
  failed a check on something new adds it there in the same PR.

## Decisions (2026-12-12, P2.5)
- Scope of P2.5 (user, 2026-12-12, all as recommended): port all three conversions the package calls, also the uint8
  RGB->Lab of `denoise_voxel_colors` that only the constant `USE_DENOISE = False` reaches; add picosha2 v1.0.1 now
  (PLAN 3.2); test the 511^3 half-step colours (medians) as a full table, falling back to samples only if CI time
  hurts (it did: 607 s in MSVC Debug on the PC; user chose 1 000 000 seeded samples, drawn with numpy's
  `RandomState` / `LegacyRandomState`, stored as seed + sha256); split into P2.5a (soft maths, RGB->Lab table, float RGB->Lab) and P2.5b (float Lab->RGB, uint8 RGB->Lab);
  write the Windows `powf` check script for P4.2 now (`notes/cpp_port/powf_check_windows.py`, local only).
- E0 for all three conversions, no deviation: OpenCV builds its Lab tables with its own softfloat and runs integer /
  IEEE float operations per pixel.

## Open items (2026-12-31)

Still open from the archived step logs; each is also in the PLAN or a decision above.
- Dependabot: `.github/dependabot.yml` should ignore `cpp/third_party/*`, and "update all dependencies" is one planned
  step (Decisions 2026-12-06).
- CI: move windows-msvc to Ninja + sccache (changes presets; CI1).
- Parity fixtures: `palette_matching/arrays.0.bin` of a fresh cloud recording differs from the committed one, as do the
  numeric, mesh_edits and mesh_rotation blobs (D1 / D2); `--check` accepts them.
- Unit tests: a few small helpers are repeated in the three P3.1b unit tests (`centroid_test`, `rotation_matrix_test`,
  `transform_test`); not part of CL1.
- P8.1: `--debug` is accepted and ignored in `itb` (debug images dropped, PLAN "Out of scope"); `--save-model` is accepted
  but writes nothing (Python pickle; `--save-model-json` is the C++ way).
- Licence (model step, before Part B ships weights): check the terms of the u2net background weights; if they do
  not fit, find another background-removal model.
- Speed (P8.3, information): the C++ speed-up on the bear is 3.6x in the cloud, below the 5x target; not a gate.
- Local golden model: `tests/test_golden_builds.py::test_local_cases_exist` fails on a machine without
  `tests/fixtures/local/` (the cloud container); on the user's PC it passes.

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
