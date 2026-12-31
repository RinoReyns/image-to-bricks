# C++ port: status (image-to-bricks)

_Started 2026-12-03. Plans in the repo: `docs/cpp_port/PLAN.md` (brick step, Part A), `docs/cpp_port/MODEL_PLAN.md`
(pictures -> model, Part B). Reel material: `docs/cpp_port/REEL_LOG.md`. Traps the checks found (clang-tidy 23, MSVC,
libc++, Doxygen, vulture, ...) and how to avoid them: `docs/cpp_port/CHECK_LESSONS.md` (one list for every step; the
step sections below only say which step found what). Private notes of the port (machines, privacy check): the
git-ignored `private/project_docs/cpp_port_status_private.md` on the user's PC. Until 2026-12-12 this file was the
claude.ai Project doc `claude/cpp-port-status.md`; it lives here now (CLAUDE.md: no Project docs)._

_CL1 (2026-12-30) moved the per-step logs of P0 to Gate P7 to `docs/cpp_port/archive/STATUS_history.md`; this file keeps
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
  (PLAN 3.3); test the 511^3 half-step colours (medians) as a full table, falling back to samples only if CI time
  hurts (it did: 607 s in MSVC Debug on the PC; user chose 1 000 000 seeded samples, drawn with numpy's
  `RandomState` / `LegacyRandomState`, stored as seed + sha256); split into P2.5a (soft maths, RGB->Lab table, float RGB->Lab) and P2.5b (float Lab->RGB, uint8 RGB->Lab);
  write the Windows `powf` check script for P4.2 now (`notes/cpp_port/powf_check_windows.py`, local only).
- E0 for all three conversions, no deviation: OpenCV builds its Lab tables with its own softfloat and runs integer /
  IEEE float operations per pixel.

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

## Open items (2026-12-30)

Still open from the archived step logs; each is also in the PLAN or a decision above.
- Dependabot: `.github/dependabot.yml` should ignore `cpp/third_party/*`, and "update all dependencies" is one planned
  step (Decisions 2026-12-06).
- CI: move windows-msvc to Ninja + sccache (changes presets; CI1).
- Parity fixtures: `palette_matching/arrays.0.bin` of a fresh cloud recording differs from the committed one, as do the
  numeric, mesh_edits and mesh_rotation blobs (D1 / D2); `--check` accepts them.
- Unit tests: a few small helpers are repeated in the three P3.1b unit tests (`centroid_test`, `rotation_matrix_test`,
  `transform_test`); not part of CL1.
- P8.1: `--debug` is accepted and ignored in `itb` (debug images dropped, PLAN "Out of scope"); `--save-model` is accepted
  but writes nothing (Python pickle; `--save-model-json` is the C++ way); the stability report and the log lines
  beyond the shape edits come with P8.2.
- Local golden model: `tests/test_golden_builds.py::test_local_cases_exist` fails on a machine without
  `tests/fixtures/local/` (the cloud container); on the user's PC it passes.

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
