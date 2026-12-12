# image-to-bricks: test suite (step 80) and findings for the clean-code refactor
_2026-11-22. A record of that time (moved from the claude.ai Project doc `claude/test-suite-and-refactor-findings.md`
on 2026-12-12). Folder copy of the log: COLOR_FIX_PLAN.md entry 80 (private notes)._

## What exists now
- `python tests/run_all.py` runs every test file in its own process (one per CPU core, slowest first). `--fast` skips the golden builds and the end-to-end runs; `--exhaustive` checks every configuration of the sweeps; `--jobs N`; a name filter is allowed.
- The older script-style tests still work unchanged. Function-style files (helpers in `tests/support.py`, incl. `stub_mesh_libraries()`; each runs on its own or via run_all):
  mesh geometry, colour mapping, colour sampling (vertex + texture GLB), rarely used colour options (--carve-gap, --color-groups 0, --harmonize), CLI options and error messages, build options, stock ledger, catalogue tools (on temp copies, so the real catalogue is never touched), colorize_mesh helpers (no OpenGL), end to end (synthetic Y-up figure through the real CLI), golden builds, base holds together, lint ratchet.
- Line coverage went from 73% to 90%. What is left is dead / DEBUG-only code, the OpenGL camera calibration + projection in colorize_mesh.py, and build_catalog.py (it is tested, but on a temp copy, so the tracer does not count it).

## Golden builds = the refactor safety net
- `tests/fixtures/public/`: robot / frog / bear (own figures from `figure_shapes.py`, meshed by `make_public_fixtures.py`, ~0.6 MB GLB each, committed). Three option sets:
  - robot: general clean-up, stock + L pieces, bricks first, merge, anchor
  - frog: colour list + alias, layered base, base fill from stock
  - bear: trim ring + trim snap, pond base zone, PDF
- `tests/fixtures/local/`: the local regression model (GLB, base layout and stock snapshot copied there; never committed). The test skips when the files are missing.
- Each case freezes: the inventory CSV, the stock report CSV, a sha256 fingerprint of every piece (all PlacedBrick fields + grid + base + accents) and the environment. Only the result-defining libraries (numpy, scipy, opencv-python, trimesh, pillow) are compared; the Python version is recorded but ignored.
- FROZEN on the PC 2026-11-21 (py3.10, numpy 2.2.6, scipy 1.15.3, opencv 5.0.0.93, trimesh 4.12.2). Verified: identical on Python 3.12 with the same libraries. Public cases: PC == cloud; local model: PC != cloud (finding 2), so the cloud keeps its own frozen copies to check each refactor step before handing it over.
- The goldens use about 45 options. For bigger refactors, the cloud also runs a differential check (`/home/claude/tools/diff_builds.py`): the same commands with the old and the new tree, comparing pieces, CSVs and the console log (~25 more options). Used in steps 5 and 6: identical.
- Proven sensitive: KMEANS_K 16->12 or STAGGER_BONUS 1.5->0 make it fail and name the first differing inventory line.

## Findings
1. **Bug (fixed, regression test)**: assign_voxel_colors crashed on meshes with fewer than 16 triangles (k-d tree asked for 16 neighbours). Real models were not affected.
2. **Results depend on library versions, not on the Python version**: PC (numpy 2.2.6, scipy 1.15.3) vs cloud (numpy 2.5.3, scipy 1.18.1). Public cases are identical; the large local model is not (958 vs 973 pieces; the first difference is the unique RGB count before k-means). Python 3.10 -> 3.12 with the same libraries: identical. Each environment is deterministic on its own.
3. **requirements.txt was stale**: resolved in step 4 (pip-compile).
4. **Missing input file gives a raw traceback** (trimesh ValueError). Validate the GLB path at the CLI edge with a clear message.
5. **Dead code**: removed or put behind `--debug` (done; step 6 also removed LAB_TABLE and _chroma).
6. **colorize_mesh.denoise_outliers smears a highlight** instead of removing it: all vertices are updated at once, so neighbours of a bright vertex count as outliers too. Fix idea: replace only local maxima of the deviation, or use the neighbour median. Behaviour change, so after the refactor.
7. **Global mutable configuration**: resolved in step 5.
8. **mesh_handler.py (2,700 lines)**: resolved in step 6 (15 modules, the largest 442 lines).
9. The "dark neutral -> Black" rule (BLACK_L_MAX 52) explains the D1 run 1: dark-grey overalls became Black even though Dark Bluish Gray is nearer. It does not fire when Black is not in --colors (test covers both).
10. **Windows-only test failures (fixed in the tests)**: open files cannot be deleted on Windows (use `support.load_image`), and Arial vs DejaVu fonts change label fitting (`test_layer_maps` is now font-independent).
11. **Instruction pictures differ between machines** because of the font: ship a font file with the project (e.g. DejaVu Sans) so the maps are identical everywhere.
12. **mypy results depend on the numpy version**: numpy >= 2.3 gives a bare `np.ndarray` default type arguments, numpy 2.2 (pinned) reports "Missing type arguments". Rule: annotate as `NDArray[...]`; ruff TID251 bans bare `numpy.ndarray` (legacy uses are on the ratchet list), so the cloud catches it too.
13. **pip-tools vs pip**: pip-tools 7.5.3 and 7.6.0 fail with pip > 26.0 (`stdlib_pkgs` import). Keep the venv on pip 26.0.1 until pip-tools catches up. pre-commit 4.7.0 needs Python > 3.10.
14. **Old tests grepped cli.py's source text** for exact lines (8 files); any rewrite broke them. Replaced by real checks in `tests/test_options.py` (command line -> option field).
15. **Line endings**: Windows git (core.autocrlf) checked files out with CRLF after `git am`, and `ruff format --check` (line-ending = lf) then fails on every file. `.gitattributes` (`* text=auto eol=lf`) fixes it for every checkout; patches that change line endings need `git am --keep-cr`.

## Test speed-up (2026-11-21)
- `test_base_connect` + `test_base_loose` (they only printed bad setups, never failed) -> `test_base_holds_together.py`: a real test on 160 seeded setups incl. the extremes; `--exhaustive` checks all 3,200 (split into `--jobs` processes).
- `test_cleanup`: 2 shapes by default, 4 with `--exhaustive`.
- Normal run about 90 s; exhaustive on the PC: 160 s with all cores (69 processes).

## Step 4: strict checks (2026-11-21)
- Python: 3.12 minimum (`.python-version`, the PC venv), CI runs a matrix of 3.12 and 3.13.
- `pyproject.toml`: strict ruff (E W F I N UP B SIM C4 RET PL C90 ANN D RUF ERA ARG FBT TID251) and mypy `--strict` (python_version 3.12). Project docstring style: D205/D209/D213/D203/D401/D403 off. Tests: no docstrings / annotations needed, magic numbers and stub-before-import allowed.
- "Not clean yet" lists (the ratchet): ruff codes per file and mypy `ignore_errors` modules. `tests/test_lint_ratchet.py` fails when an entry is already clean, so the lists only shrink. New code must be clean (never add entries). The refactor is done when both lists are empty.
- `.pre-commit-config.yaml`: ruff lint + format, mypy, basic file checks; every hook uses the tool installed from `requirements-dev.txt`.
- `.github/workflows/ci.yml`: Ubuntu, Python 3.12 + 3.13, pinned requirements, pre-commit + `run_all`.
- Dependencies: `requirements.in` / `requirements-dev.in` (direct packages, exact versions) -> `pip-compile` -> `requirements*.txt`; `.github/dependabot.yml` bumps only the direct packages weekly (plus GitHub actions).

## Step 5: BuildOptions instead of module globals (2026-11-22, commits 5a-5f)
- `image_to_bricks/options.py`: frozen dataclasses per area (Voxel, Colour, Shape, Packing, Repair, Base, Output) grouped in `BuildOptions`; defaults only there. `scale_boxes(options, factor)` (--boxes-for-studs) returns new options.
- `cli.py`: `build_argument_parser()`, `options_from_arguments()` (all parsing and validation, same messages), `load_stock()`.
- The pipeline takes `options` and `stock` as arguments; ~75 module globals and the temporary `configure()` bridge are gone. The automatic base margin is recorded in `LegoModel.base_margin`.

## Step 6: mesh_handler split into modules (2026-11-22, commits 6a-6d)
- 6a: `support.stub_mesh_libraries()` replaces the trimesh / tqdm stub lines in 41 test files (24 test modules became type-clean).
- 6b: `mesh_handler.py` -> `mesh/` loading, voxelize, shape_edits; `colours/` palette_matching, surface_cleanup, colour_sampling, hand_edits, cape_carve; `packing/` layer_packer, placement, accents; `base/` stand, base_pieces; `analysis/debug_images`; `pipeline.py`. Code moved unchanged; the layer packer is its own module so placement -> base_pieces -> layer_packer has no cycle; `BLACK_ID` in consts.py. The "not clean yet" lists moved with the code (no new rule broken anywhere).
- 6c: public names for helpers used across modules; `mesh_processing` -> `pipeline.build_model`.
- 6d: `.gitattributes` (finding 15).
- Checks: goldens identical, 53/53; differential old vs new: identical pieces, CSVs and logs.

## Next
1. Work down the "not clean yet" lists module by module (names, small functions, type hints, docstrings), smallest / most-used modules first, goldens green after each.
2. Split the CLI (argument groups per option area); clear error for a missing input file (finding 4). Clean `colorize_mesh.py`.
3. Before the first push: README, `docs/architecture.md`, final history check; push only `main`.
