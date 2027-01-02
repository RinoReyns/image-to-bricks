# C++ port: status (image-to-bricks)

_Started 2026-12-03. Plans in the repo: `docs/cpp_port/PLAN.md` (brick step, Part A), `docs/cpp_port/MODEL_PLAN.md`
(pictures -> model, Part B). Reel material: `docs/cpp_port/REEL_LOG.md`. Traps the checks found (clang-tidy 23, MSVC,
libc++, Doxygen, vulture, ...) and how to avoid them: `docs/cpp_port/CHECK_LESSONS.md` (one list for every step; the
step sections below only say which step found what). Private notes of the port (machines, privacy check): the
git-ignored `private/project_docs/cpp_port_status_private.md` on the user's PC. Until 2026-12-12 this file was the
claude.ai Project doc `claude/cpp-port-status.md`; it lives here now (CLAUDE.md: no Project docs)._

_CL1 (2026-12-30) moved the per-step logs of P0 to Gate P7, Gate P8 (2026-12-31) those of Gate P7 to P8.2, and Gate P9
(2027-01-01) those of Gate P8 to P9.2c, to `docs/cpp_port/archive/STATUS_history.md`; this file keeps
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

## Open items (2026-12-31, updated at Gate P9 2027-01-01)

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
- Reel R6 (P9.4): the bear built on the Android phone is still to film (user).
- Android app, later (user, P9.2c): an option to change the brick colours from the app.
- Local golden model: `tests/test_golden_builds.py::test_local_cases_exist` fails on a machine without
  `tests/fixtures/local/` (the cloud container); on the user's PC it passes.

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
- Open: P10.1 (macOS arm64 on the user's Mac: `macos` preset, ctest, `report.py --require`, `compare_builds.py --itb`;
  write the result here); Reel R6; the open items above. Next: Gate P10 (Opus).
