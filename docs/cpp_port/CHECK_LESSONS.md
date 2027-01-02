# C++ port: traps the checks found

Read this before writing C++ or parity-tool code for the port. Every entry is something a check failed on (mostly in CI,
after the code had passed the checks run while writing it), with the way to write it right from the start. When a check
finds a new trap, add it here in the same PR. The rules themselves are in `docs/CLEAN_CODE_SKILL.md` and
`PLAN.md` section 5; check exceptions need the user's yes (`PLAN.md` 5.6).

Why CI finds more: CI runs the pinned clang tools (clang-tidy / clang-format 23), MSVC, libc++ (macOS, iOS, Android),
Doxygen, gersemi and vulture. A cloud session usually has clang-tidy 18, gcc / clang with libstdc++ and none of the
others, so code that passes there can still fail in CI.

**Run the pinned clang-tidy in the cloud** (found in P3.1a: tidy 18 passed code that CI's tidy 23 rejected, three CI
rounds): PyPI is usually reachable, so install the version that `requirements-dev.in` pins into a throw-away folder and
run it with the project's `.clang-tidy` on every changed source and test file before saying they are clean:
`pip install --target /tmp/ct23 clang-tidy==<version of requirements-dev.in> --break-system-packages`, then
`PYTHONPATH=/tmp/ct23 /tmp/ct23/bin/clang-tidy -p <build folder with compile_commands.json> --quiet <file>`. A file
that includes headers outside the compile database needs `-- -std=c++20 -I include`. Tests have the magic-number checks
off (`PLAN.md` 5.6). The install is per session: a new session installs it again.

## clang-tidy 23

- **Trailing comma** in every multi-line braced initializer, also designated initializers and the last member of a
  `print_metric_line({...})` (`readability-trailing-comma`). It also wants one after the inner braces of
  `std::array<T, N>{{...}}`: use `std::to_array<T>({...})` instead.
- **Ranges algorithms** where `std::ranges` has one (`modernize-use-ranges`): `std::ranges::upper_bound(range, value)`,
  not `std::upper_bound(begin, end, value)`. clang-tidy 18's `misc-include-cleaner` then wrongly says no header provides
  `std::ranges::upper_bound` although `<algorithm>` is included; tidy 23 accepts it, so ignore that tidy-18 message.
- **Signed vs unsigned comparisons** with `std::cmp_equal`, `std::cmp_less`, ... from `<utility>`
  (`modernize-use-integer-sign-comparison`).
- **No unchecked container access** (`cppcoreguidelines-pro-bounds-avoid-unchecked-container-access`): `.at()`, never
  `[]`; for JSON `emplace` / `at`, never `json[key] = ...`. `std::span` has no `.at()` in C++20: pass a `std::vector`
  by const reference where single elements are read.
- **No iterator arithmetic on `std::array`** (`cppcoreguidelines-pro-bounds-pointer-arithmetic`): its iterator is a
  pointer in libstdc++, so `end() - n` counts as pointer arithmetic. Use indices with `.at()`.
- **`reserve`** before every loop that fills a vector (`performance-inefficient-vector-operation`).
- **Parentheses** around a product inside a sum: `(a * b) + c` (`readability-math-missing-parentheses`).
- **Widening a product**: an `int` product used as `std::size_t` (`bugprone-implicit-widening-of-multiplication-result`,
  found in a test in P2.3c): cast the factors first, `static_cast<std::size_t>(a) * b`.
- A helper must not return its const-reference parameter (`bugprone-return-const-ref-from-parameter`).
- **No `<<`, `>>`, `&`, `|` with a signed operand** (`bugprone-signed-bitwise`, not in tidy 18; CI failed on it in
  P2.5a): `1U << bits` cast to `int` for constants; for values that are never negative, `/` and `%` by the power of
  two; for a signed value that can be negative (OpenCV's `steps >> 6`, `steps & 63`), mask the `std::uint32_t` cast
  and divide the rest exactly.

- **`[]` on a `std::span` is flagged too** (`cppcoreguidelines-pro-bounds-avoid-unchecked-container-access`): after the
  bounds check use `span.subspan(index, 1).front()`; for a vector or JSON value `.at(index)`. Test helpers that compare
  sequences take `const std::vector&` and use `.at()`.
- **A trailing comma costs lines**: a braced list with a trailing comma is formatted one element per line, so a
  function that held a few such lists can pass the 30-line limit (`readability-function-size`); split it first.
- **Test helpers count as functions for `bugprone-easily-swappable-parameters`**: a helper `scaling(double x, double y,
  double z)` fails like library code; take a `Point` or a small struct.

## clang-tidy (both versions)

- **Two adjacent parameters of convertible types** (`bugprone-easily-swappable-parameters`), also `double` next to
  `std::size_t`: pass a small struct with designated initializers (`UniformBounds{.low = ..., .high = ...}`).
- **A constant seed** for a standard engine (`cert-msc51-cpp`), also in tests: seed through a function parameter
  (`make_engine(std::uint32_t seed)`).
- **Names the standard requires** (`result_type` of a seed sequence) fail `readability-identifier-naming`: that needs a
  `NOLINTNEXTLINE` with a reason and the user's yes (PLAN.md 5.6).
- **Optional access**: `bugprone-unchecked-optional-access` does not see `ASSERT_TRUE(opt.has_value())`; write
  `if (!opt.has_value()) { FAIL() << ...; }`.
- **Test size**: gtest macros count into `readability-function-cognitive-complexity`; split a test with many EXPECTs.
- **No recursion** (`misc-no-recursion`): walk with a stack or a list of cells to visit. Nesting depth at most 3: split
  the inner loop into a function or fold conditions into one `while`.
- **NaN guards** (`readability-simplify-boolean-expr`, P2.5b): it rewrites `!(x >= 0 && x <= n)` by De Morgan into
  `x < 0 || x > n`, which lets NaN through. Write the NaN test out: `std::isnan(x) || x < 0 || x > n`.
- **Includes** (`misc-include-cleaner`): include what you name, e.g. `<optional>` for `std::nullopt`,
  `<nlohmann/json_fwd.hpp>` next to `json.hpp` when `nlohmann::json` is named; drop includes nothing uses any more.
- **Enums** `enum class X : std::uint8_t` (`performance-enum-size`). **Statics**: no static `std::vector<std::string>`
  (`cert-err58-cpp`); use `constexpr std::to_array<std::string_view>({...})`.
- **Members**: every struct member has an initializer (`count{0}`); no const or reference data members
  (`cppcoreguidelines-avoid-const-or-ref-data-members`; use a lambda instead of a visitor struct holding a reference);
  no redundant initializer such as `weights{}` (`readability-redundant-member-init`).

## Compilers and standard libraries

- **MSVC**: a `std::array` iterator is a class, not a pointer: never `const auto* found = std::ranges::find(...)`; for
  lookups in small tables use a loop.
- **GCC 13** `-Werror=null-dereference` fires on `std::string(istreambuf_iterator, istreambuf_iterator)`: read a binary
  file with `std::filesystem::file_size` + `stream.read`.
- **libc++ and MSVC** take a user seed sequence in `std::mt19937::seed` (P2.4, CI-checked); `std::seed_seq` and the
  standard distributions give other numbers than numpy / CPython, and the source rules forbid the distributions.

## Doxygen (warnings are errors)

- A definition in a `.cpp` uses the same parameter types as the documented declaration (`nlohmann::json`, not an alias),
  else it counts as undocumented.
- Every documented member with a return type needs `@return`, trivial getters too.

- A struct member, a constructor parameter and a return value are documented in private headers (`src/**/*.hpp`) too,
  and in `include/`: Doxygen reads both (`///<` after the member).

## Formatting

- Never run clang-format on CMake files (gersemi formats them).
- pre-commit's clang-format 23 may reformat files on the user's PC: re-read the PC copy before the next edit and change
  that copy, never overwrite it with an older cloud copy.

## Parity tests

- **Samples can miss what a full table catches** (P2.5a): swapping two additions of one XYZ row of the Lab table
  changed the full colour table, but none of 4096 seeded samples (1 000 000 seeded samples did see it). Where the
  inputs are a finite set, test all of it (sha256 of the table) or at least a million of them; plant an
  order-of-operations defect to see that the test bites.
- **Full tables in Debug builds**: 133 M conversions plus sha256 of 1.6 GB took 13 s in Release but 607 s in an MSVC
  Debug build (2 min with gcc Debug). Time a big parity test in MSVC Debug before relying on it.
- **The call shape is part of the result** (P2.5a): OpenCV's `cvtColor` runs a SIMD loop for 8 or more pixels in a row
  and a scalar loop otherwise; for float Lab->RGB the two differ in the last bits. Record fixtures with the shape the
  package passes (`reshape(-1, 1, 3)`) and port the loop that shape reaches.
- **Thresholds need edge values** (P2.5b): `L <= 8` changed to `L < 8` in Lab->RGB passed the full 2^24 table and a
  million random samples; only a grid of edge values (8 and one float step either side) failed. Put the exact
  thresholds of the ported code into a small fixture next to the hashes.
- **Expected floats in tests**: write them with 9 significant digits (`%.9g` of the float32); 8 digits can name the
  neighbouring float.
- **A max-error metric must not skip NaN** (Gate P2): `std::max(largest, std::abs(expected - actual))` keeps `largest`
  when the difference is NaN (`largest < NaN` is false), so C++ output with NaN passed the gaussian metric and its
  `EXPECT_LE`. Count a NaN difference (and a differing size) as infinite; plant a NaN to see the test fail.
- **numpy matrix products are fused** (P3.1a): OpenBLAS adds the products of `np.dot` / `@` with fused multiply-add, so a
  plain `a*b + c*d` loop differs in the last bit (1 ulp in one test case). Use `std::fma` for every product after the
  first (the compile flag `-ffp-contract=off` keeps the compiler from doing it for us). numpy's `einsum` of 4 values
  adds `(a0 + a2) + (a1 + a3)`.
- **`util.allclose` of trimesh is peak-to-peak** (`ptp(a - b)`), not `max(abs(a - b))`: copy the rule that the library
  has, not the one its name suggests (P3.1a).
- **Partial designated initializers** (`Type{.a = 1}`) trip gcc `-Wmissing-field-initializers` unless every other member
  has a default initializer, and `{}` initializers trip clang-tidy `readability-redundant-member-init`: build such test
  values with a helper or by assigning fields.

- **A new fixture type needs a `.gitignore` exception** (P3.1a): `*.glb` is ignored except under `tests/fixtures/**`,
  so `git add -A` skipped the 12 synthetic GLB files; CI then failed with "missing (not committed)". After recording
  fixtures run `git status` and check that every new fixture file is listed; `git check-ignore -v <file>` names the rule.
- **The Android runner pushes every file of `tests/fixtures/public` except the ones only Python reads** (`*.py`,
  `*.expected_environment.json`, `*.expected_fingerprint.txt`, no list of names): a new test file there needs no change in
  `cpp/tools/run_android_tests.py`. Before, a list of names was kept by hand and `golden_cases.json` (read by a
  new parity test) was missing on the device.

## CMake link order (FX3, CL1)

- A repeated library on a link line (macOS: `ld: warning: ignoring duplicate libraries`) is not always an include cycle.
  CMake keeps the order of a `target_link_libraries` / `DEPENDS` list and puts what the listed libraries bring along
  after it, so `itb::core itb::numeric` (alphabetical, while `numeric` depends on `core`) gives `core numeric core`.
  Write each list with the library that depends on the others first; `itb_check_link_order` fails the configure step
  otherwise, and also when a listed library is needed by an unlisted one that only comes along (`cpp/cmake/ItbModule.cmake`).
- To look for it without a Mac: `ninja -t commands <target>` or the `LINK_LIBRARIES` line of `build.ninja` shows the
  link line; any `libitb_*.a` twice is the warning.
- `add_subdirectory` goes from the lowest module up: the check reads the `LINK_LIBRARIES` of libraries that exist
  already.
- Run clang-tidy by hand on every changed file with a build folder configured as
  `cmake --preset linux-tidy -DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DITB_ENABLE_CLANG_TIDY=OFF`, then
  `clang-tidy -p build/linux-tidy <file>`; the cached tidy build misses findings. `misc-include-cleaner` wants the header
  that declares each used name (`SampledRgb` is in `mesh_colours.hpp`, `PaletteMatcher` in `palette_lab.hpp`) and no
  header that is not used directly.

## Docs

- **Docs do not repeat pinned versions.** Name the file that holds the pin (`requirements-dev.in`, the submodule in
  `cpp/third_party/`, the workflow file) so a Dependabot bump does not leave a stale number behind. Dated entries
  (STATUS.md, "Decisions" and the review sections) record what was true that day and stay as they are. A version
  stays in a doc only when the number itself is the rule (a tolerance, "clang-tidy 18 locally, the CI pin is newer").

## Python tools and tests (ruff, mypy, vulture)

- **vulture 2.16** (pre-commit, whole project, 60 % confidence): no NamedTuple field or attribute that is only written,
  never read as an attribute in Python (a field used only through the JSON encoder counts as unused); no attribute
  assignment like `context.prec = ...`, use `localcontext(prec=...)`. Run it in a cloud session from a git clone of its
  `v2.16` tag: `PYTHONPATH=<clone> python -m vulture` in the repo root.
- **mypy**: a NamedTuple field named `count` clashes with `tuple.count` (use `region_count`, `draw_count`).
- **mypy (pre-commit)** runs without pytest: no `import pytest` in tests (no `@pytest.fixture`); share work between
  tests with a `functools.cache` function (P2.5a).
- **Fixtures of platform-dependent results** (numpy `exp`, `log`, `power`, `pow`, `standard_normal`) differ between the
  PC and Linux: draw inputs as integers (plus `np.ldexp`), record outputs that depend on such functions on the Windows
  PC, and keep the cloud's numpy version in mind (it may be newer than the pin).

## Mesh transforms (P3.1b)

- **A tolerance hides last-bit defects.** Cases that are compared within 1e-9 (D2) cannot show a wrong order of the fused
  products. Test the exact part on its own: feed the recorded numpy sines and cosines to the matrix builder and compare
  bit for bit (`mesh_rotation/rotation_matrices.json`). Plant the defect once to see that the test fails.
- **`np.average` is not a plain sum.** The numerator is sequential and the denominator is numpy's pairwise sum
  (checked for n up to 100 000); a sequential denominator is off by about 1e-14.
- **Windows and Linux libm differ.** The UCRT and glibc `sin` / `cos` differ in the last bit for about 1775 of 27 921
  angles (multiples of 90 degrees agree). Record trig fixtures on the PC and keep a tolerance (D2) for the others.

## Voxelising (P3.2a)

- **Compare a canonical form when the reference numbers things by hash.** trimesh numbers the midpoints of
  `subdivide_to_size` in the order of numpy's row hashes; a port cannot and need not copy that. Record what does not
  depend on it (counts, the triangles as corner positions turned to their smallest corner and sorted) and compare that.
- **A limit compared with `>` needs a case exactly on it.** Planting `>=` for the edge length passed every case until
  one had an edge of exactly half the pitch (`edge_exactly_half_pitch`, pitch 8, side 4).

## Downsampling (P3.2b)

- **Choose cases with Python mutants first.** Swapping two search steps of `_reconnect` changed none of the first
  seeded grids; a mutated copy of the Python function over 300 seeds found the grids that show it (seeds 55 and 65),
  and the same for the size tie. Then plant the defect in C++ to confirm.
- **Plant each threshold on its own.** One shared `count >= needed` comparison hides which threshold a case covers:
  plant `>` per threshold (`std::nextafter` on one needed count) and make sure each fails a case.
- **Some branches cannot be seen.** The path cell that is the reached target is already kept, and a thin threshold at
  or above the threshold adds nothing: dropping either changes no grid. Say so instead of hunting for a case.
- **A planted defect must compile.** A plant that leaves a function or parameter unused fails the `-Werror` build, and
  the old test program then reports the previous plant: check the build result of every plant.
- **A test file needs its runner line.** `tests/run_all.py` runs each file as a script, so a file of `test_*` functions
  without `if __name__ == "__main__": support.run_tests(globals())` calls none and still "passes" (three `test_cpp_*`
  files did, P3.1b to P3.2a). End every new test file with it and see its "N passed" line once.
- **Hand-written trimesh meshes for fixtures:** `trimesh.util.concatenate` is typed as returning `Geometry` (mypy
  fails); build the `Trimesh` from stacked vertices and offset faces with `process=False`.

## Fixture packing (FX1)

- **`return Fixture(a, b);` is a finding** (`modernize-return-braced-init-list`, clang-tidy 23): return `{a, b}` when
  the constructor is not `explicit`.
- **Two parameters that convert into each other are "easily swappable"** (`bugprone-easily-swappable-parameters`: two
  `std::string_view`, or a string and a `string_view`): pass a small struct that holds one of them (here the
  `ArrayEntry` of the array) instead of two texts.
- **A call whose last argument is a designated initialiser over several lines needs the trailing comma**
  (`readability-trailing-comma`): `.size = ...,` before the closing brace.
- **A loop replaced by a helper can leave its include unused** (`misc-include-cleaner`: `<algorithm>` after the
  `std::ranges::sort` loops moved into `Fixture::case_names`). Check the includes of every file the edit touched.
- **The pack of a folder is read once per run** (`Fixture` keeps it): a unit test that writes packs must use a folder of
  its own per test, or a later test reads the first one.
- **Plant a defect where the writer cannot hide it.** The writer stores an equal array once, so an output array that is
  also an input changes both and the test sees nothing; pick an output array that no input names. A 1-bit change of
  `0.0` (last byte XOR 1) is about 1e-303 and stays under the 1e-12 of the gaussian arrays: flip the top exponent bit.
- **A mechanical edit of many test files needs the linters afterwards.** The scripted edit left an empty `for` loop in
  four Python tests; `ruff` and the run of every `tests/test_cpp_*.py` found it, so run both after such an edit.

## Compact fixture JSON (FX2)

- **Never write a `cases.json` with `json.dumps(indent=...)`**: it puts every number of a shape on its own line (a
  golden pack had 32 000 lines). Go through `FixturePackWriter` (`compact_json_text`); the test
  `test_every_committed_pack_is_written_compactly_and_fits_one_file` fails for a pack written another way.
- **`--check` compares parsed packs, not text**, so it cannot see a format change: the text rule is that test, and
  the check that a format change changed nothing is: parsed JSON equal to before, the blobs byte for byte, the same
  `PARITY|` lines of `itb_parity_tests` (sorted, `diff` empty), `report.py` totals equal.
- **A planted defect in a pack must edit a value the case really uses**; check that the plant script found its target
  (a regex that matched nothing "passed" `--check` once).

## Shape edits (P3.3)

- **A box is not always a Python slice.** `thicken_thin` and `widen_joints` compare `box[0].start <= z < box[0].stop`, so
  a negative layer means something else than in `grid[box]`. Read how each axis of a box is used before calling
  `clip_cell_range`, and give negative bounds a case per function.
- **A golden stage can cover one function of several.** `fix_gaps_and_pinholes` runs four fixes; on the robot three of
  them change nothing. Compute that with Python first, then compare the stage with the one ported function.
- **Three nested loops with an `if` are too deep** (`readability-function-size`, nesting 3): loop over the offsets of the
  grid with `unravel_index`, or move the inner loop into a helper that returns the cells.
- **Float ties need a case that only rounding breaks.** Three hanging cells can be equally far from their mean on paper
  and differ in the last bit; without such a grid a distance computed another way passes.

## Colour sampling (P4.1a)

- **`np.dot` of two vectors depends on the CPU.** OpenBLAS picks its `ddot` kernel at load time: the AVX-512 kernel
  adds with fused multiply-add into a sum that starts at +0.0, the Haswell, Zen and older kernels add otherwise. The
  barycentric fixtures recorded on an AVX-512 machine failed `--check` on some CI runners and not on others (the job
  that failed changed from run to run). Reproduce with `OPENBLAS_CORETYPE=Haswell` (or `Nehalem`, `Zen`) before the
  Python process starts. Fix chosen (user, 2026-12-24): the Python reference adds plain products from the left
  (`_sum_of_products`); `test_cpp_colour_sampling_fixtures.py` writes the fixtures again under the Nehalem kernel.
  Before porting Python that calls `np.dot` / `@` on vectors, run its fixture writer under two kernels.
  numpy's `np.dot(matrix, [1, 1, 1])` (a matrix-vector product) added the columns from the left under every kernel
  tried (Haswell, Zen, SkylakeX, Sandybridge, Nehalem).
- **A sum of zeros needs a bit-for-bit metric.** `np.array_equal` and `==` treat -0.0 and 0.0 as equal; the fuzz found
  the signed zeros only because it compared bits (`count_not_bit_identical` does).
- **Library code built on `std::nth_element` / `std::partition` is not the same on every platform.** scipy's cKDTree
  uses both to build its tree, so the order of equal distances in a query depends on the C++ library scipy was built
  with (D3). Look for such calls before copying a library's tie behaviour.
- **Some limits cannot be reached.** Planting `>=` for trimesh's `d2 > -tol.zero` (edge AC) and `(d4 - d3) > -tol.zero`
  (edge BC) changed no closest point in the fixtures nor in a mutant search of 3000 lattice triangles with points on
  the limit: with a product exactly on `-tol.zero` an earlier region (corner A or edge AB) answers first. The other
  limits each fail a case (`closest_point_zero_limit` needs the obtuse triangle for edge AB).
- **Doxygen needs `@return` and `@param` on every member, also of a class defined in a `.cpp` file** (first CI run of
  P4.1a): `WARN_NO_PARAMDOC` failed on `operator=`, `candidate_count`, `proxy_triangles` and on the members of the
  pimpl class `NearestTriangleFinder::Tree` in `nearest_triangles.cpp` (`INPUT` holds `src`, and local classes are
  extracted; the anonymous namespace is not). Run Doxygen before handing over: the cloud has none, but the release
  binary from GitHub runs (`doxygen-1.9.8.linux.bin.tar.gz`, the Ubuntu 24.04 version of CI): `doxygen Doxyfile` in
  `cpp/`.
- **The fixture lesson above applies to every new writer** (first CI run of P4.1a): `colour_sampling_fixtures.py` drew
  coordinates with `standard_normal`, and CI's Linux `--check` found other bits than the PC's recording in the inputs
  of the `normal` case. Before recording, grep the new writer for `standard_normal`, `normal(`, `exp`, `log`, `power`
  and `**` of floats; draw integers and scale them with `np.ldexp`.

## Colour sampling (P4.1b)

- **A matrix-vector product can depend on the CPU too.** `uv[triangle].T @ bary` (a transposed 3 x 2 matrix times a
  vector) gave the plain left-to-right sum under the Nehalem, Haswell, Zen, Sandybridge and Prescott kernels, but under
  SkylakeX (AVX-512: the PC, the cloud) only in 77 % of 100 000 random cases. The P4.1a note that `np.dot(matrix,
  [1, 1, 1])` adds from the left under every kernel does not carry over to other shapes and strides: test each call.
  Fix (user, 2026-12-24, decision card): `colour_at` adds with `_sum_of_products`.
- **Random fixtures hide last-bit differences behind truncation.** With the planted `@` back in `colour_at`, the
  random texture cases still wrote the same bytes under both kernels: a last bit of u rarely moves `int(u * (W - 1))`.
  Only designed points showed it: texture coordinates whose left sum is exactly a whole number while another order is
  not (np.mod gives 0 instead of almost 1), and a sum so slightly negative that np.mod gives exactly 1.0. The same for
  the float32 best distance: no random case had a later face nearer by less than float32 rounding; a tilted plane
  next to one cell does. Before trusting a writer, plant the defect and see the fixture change.
- **Not every mutation is a defect.** `centre = origin + index * pitch` equals `origin + index * (2 * (pitch / 2))`
  (halving and doubling are exact), and `float(double(c) / 255)` equals `float(c) / 255f` for every whole c: no case
  can tell them apart, so they are not counted as missed planted defects. `middle = centre` is a defect (other bits on
  a decimal frame) and needs the `face_points_inexact_frame` case.
- **The P3 mesh fixtures differ under the Nehalem and Sandybridge kernels too** (`mesh/parent_child` vertices,
  `mesh_edits/no_rotation` after the rotation; found 2026-12-24 running `make_stage_fixtures.py --check` under
  `OPENBLAS_CORETYPE`), not only under Prescott as P4.1a noted. Haswell and Zen match. Open: a CI runner with such a
  kernel would fail `--check` on them.
- **Python fails on a mesh of one triangle** (`cKDTree.query(k=1)` returns no candidate axis, `_colour_batch` raises
  IndexError). The C++ code raises `itb::Error` there; the fixtures use at least two triangles.

## Palette matching (P4.2)

- **numpy's float32 maths is CPU-dependent on x86-64.** `sin`, `cos`, `exp`, `log` run numpy's own SIMD loops, and
  on Linux with AVX-512 `arctan2` and `power` call SVML; none is correctly rounded. Test with
  `NPY_DISABLE_CPU_FEATURES` (list in `PORTABLE_NUMERICS.md`): when the difference goes away, it is the CPU, not the
  port. Where Python can be made exact (a float32 power in float64, rounded once), change Python; else a deviation (D4).
- **`np.argsort` orders equal keys by CPU.** With AVX2 / AVX-512 the default quicksort is a SIMD sort with another tie
  order (1283 of 2000 random cases). Any sort whose ties matter needs `kind="stable"`; random cases rarely put a cut
  (the colour limit) between equal keys, so the fixture needs a case built for it (`cluster_equal_sizes_cut_by_the_limit`).
- **`np.linalg.norm` of float32 vectors adds in double.** OpenBLAS `sdot`: float products, a double sum, rounded to
  float, then `sqrtf`. The same under every kernel tested; a float sum in C++ fails `regions_*`.
- **`np.degrees` / `np.radians` of float32 multiply by a float32 constant** `180f / pi_f` (computed in float), not by
  the double constant rounded.
- **OpenCV reads a single row as a column.** `cv2.kmeans` of a 1 x 3 array sees 3 one-value points; the C++ replica
  refuses fewer than 2 points instead of copying it.
- **k-means++ sums floats in blocks of 8 before the double.** A plain double sum passed every random case of the first
  fixture; a seeded search found 40 points with K 16 where it picks other centres (`kmeans_float_blocks_of_the_centre_draw`).
  The same planted defect is invisible on 900 or 3000 points: test the replica against `cv2.kmeans` on many small
  inputs before trusting a fixture.
- **A random golden texture does not test a barycentric change.** The textured golden case (`make_textured_fixture.py`)
  puts every uv corner of a triangle on one texel corner, so the texel depends on the last bit of the barycentric sum;
  only then did the inventory change between P4.1a's `np.dot` and the left-to-right sum.
- **clang-tidy 23 on new code:** `[]` on a vector, array, map or span is flagged (219 findings in the first draft). Copy
  a span into a vector once and use `.at()`; for a `std::map` counter use `try_emplace(key, 0).first->second`, because
  `.at()` throws for a new key (a parity test failed with "map::at" after a mechanical `[]` -> `.at()` rewrite).
- **The clang compile database needs `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`**: otherwise clang-tidy fails on every file
  with "no such file or directory: '@...modmap'". The cloud's clang 18 has no ASan runtime: run linux-sanitize with
  `-DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc`.

## Gap, pinhole and corner fixes (P4.3a)

- **clang-tidy 23's analyzer reads `unravel_index` as a possible division by zero** (`clang-analyzer-core.DivideZero`):
  a loop over `values().size()` that calls `unravel_index(offset, shape)` lets it assume zero columns. Loop over the
  rows and columns instead, or over the cells of a list.
- **A struct with member functions counts as a class** (`misc-non-private-member-variables-in-classes`): keep helper
  structs plain and write their helpers as free functions. Enum constants are `UPPER_CASE`
  (`readability-identifier-naming`), loop variables at least two letters (`readability-identifier-length`: not `a`).
- **A `size_t` next to an `int` is easily swapped** (`bugprone-easily-swappable-parameters`): pass the layer and the
  limit in a small struct, or let the function change a result it is given instead of taking two grids.
- **Test constants of `std::vector` type at namespace scope may throw** (`cert-err58-cpp`): return them from a function.
- **Random dense grids hide some rules.** Seeded grids with half the cells filled had no see-through hole at all; thin
  seeded sheets with gaps were needed for `fill_pinholes`. Count what each case changes before trusting it.
- **Plant a defect where it can act.** Removing a layer's spurs before judging the next layer changes nothing (a spur
  has no cell above or below); removing them while judging the same layer does. Think about which order the rule can
  see before calling a plant missed.

## Colour clean-up (P4.3b)

- **clang-tidy 23 counts `for` + `if` + `if` as too deep** (`readability-function-size`, nesting 3): move the body of
  the outer loop into a helper (`absorb_region`, `mark_row`) instead of adding `continue`s.
- **Two grids of the same type side by side are "easily swappable"**, also `(valid, rings, z)`: put the layer between
  them, or bundle the grids in a small struct (`ColouredCells`, `VoteGrids`); two `int`s likewise (`Smoothing`).
- **A plant that leaves a function or constant unused fails the build, not the tests** (`-Werror` unused): disable
  the condition (`&& false`, `|| true`) or reorder the constant instead of deleting its use.
- **A limit with no case near it cannot be tested.** Moving the neutral chroma limit from 12 to 14 changed no case
  until the fixtures had the colourful colour nearest the limit (Sand Green, 13.53) as an enclave and as a border.
  A `>` for `>=` there cannot act at all: no palette colour has chroma 12; say so instead of counting it as missed.
- **Recording in the cloud rewrites platform-dependent arrays** of other folders (`mesh_edits`, `mesh_rotation`,
  `numeric`): restore them with `git checkout -- <folder>` and keep only the new folder and the golden packs.
- **The source rules allow 600 lines per Python file**: a fixture writer with many designed scenes needs its scene
  helpers in a second module (`colour_cleanup_scenes.py`).
- **g++ 13 with ASan also trips `-Warray-bounds` in `mesh_colours_test.cpp`** (a `std::array` copy): the local flags
  of STATUS State cover it.

## Hand edits (P4.3c)

- **Doxygen in CI does not read anonymous namespaces** (`EXTRACT_ANON_NSPACES` is off), so missing `@param` /
  `@return` of `.cpp` helpers pass it. To check them, run Doxygen once with `INPUT` = the new files and
  `EXTRACT_ANON_NSPACES = YES` (the tests too).
- **`bugprone-easily-swappable-parameters` skips parameters used together** (`lego.shape() != grid.shape()`): a
  function that only passes two grids on gets the finding; its own shape check both fixes it and gives a clearer error.
- **The function body is nesting level 1**: `for` + `for` + `if` already reaches level 4. Build the list of cells or
  lines first (`oval_cells`, `lines_of_layers`), then loop once.
- **A limit that integers can never reach cannot be planted.** The rim test `radius > 1` and the cap `min(band, n - 1)`
  of `band_index`: the doubled offset and the doubled size always differ in parity, so no cell lies exactly on the
  rim (checked for every box up to 200 x 200). Prove it before calling the plant missed.
- **A table fixture needs only its outputs.** The band table stored the rows (box, cell) next to each band: 1.3 MB.
  Storing the loop bounds and the bands as uint8 (band + 1, 0 outside) and letting the C++ test walk the same loops
  gave 227 KB, with the cells one around each box included.
- **numpy's `nextafter` around a library call is a cheap libm stand-in**: patching `np.hypot` to return one ulp below
  showed the float code changing band on an edge cell, which the integer code does not.
- **Rebuild after a planting run.** The script restores each source file but leaves the last plant's binaries: a test
  run right after it fails for no reason. Build again before the final runs.

## Gate P4

- **`std::span` has no `at()` before C++26**, and clang-tidy 23 refuses its `operator[]`
  (`cppcoreguidelines-pro-bounds-avoid-unchecked-container-access`). To combine two grids cell by cell, use
  `std::ranges::transform` over both `values()` spans into a sized vector.

## Fixture size (P5.1, user's rule 2026-12-25)

- **Optimise fixtures for lines: store only what cannot be read or computed.** The first P5.1 pack had 10 583 lines
  (one case per golden layer, 296 of them, each copying its cells, and every None input written out); FX2 had just cut
  all 19 packs to 21 622 lines together. Before writing a fixture writer:
  - Name inputs that are already committed instead of copying them: a golden stage (`golden_case`, `stage`) or a file of
    `tests/fixtures/public` (`stock_file`); the C++ test reads them.
  - One case per chain or per grid, not per layer or per call: stack the outputs (rows that start with z, a
    [z, y, x] stack of 2-D results), and compare layer by layer in the C++ test, each layer on Python's result below.
  - Leave out None inputs and default flags; the C++ test treats a missing key as the default.
  - Count lines before reporting: `wc -l cpp/tests/parity_data/*/cases.json`. A new pack should stay near the size of
    the existing ones (most are under 2 500 lines); `test_cpp_compact_json.py` fails any pack over `MAX_PACK_LINES`
    (4 100, the frog pack is 4 024). Raise that limit only with the user's yes.
- Fixtures are still committed, not generated at test time (FX2: the Android, iOS and MSVC jobs have no Python).

## Layer packer (P5.1)

- **A vector of small structs written as brace pairs is a clang-tidy 23 finding** (`modernize-use-designated-initializers`,
  13 findings for `{{4, 4}, {2, 4}, ...}` of `Footprint`): keep such a table as `std::to_array<std::array<int, 2>>` and
  build the structs in a loop with designated initializers (`standard_sizes`, the test helper `footprints`).
- **`std::ranges::contains` is C++23**: with C++20 write `std::ranges::find(range, value) == range.end()`.
- **A `std::optional` member breaks partial designated initializers** (`{.is_flipped = true}` failed clang's
  `-Wmissing-field-initializers`): give it `{std::nullopt}`; tidy 23 does not call that redundant.
- **A penalty constant can hide behind other sizes.** Halving the stack penalty changed no case without stock: a
  smaller piece inside the stacked footprint always scores more. Only a stock that owns just the stacked size and single
  studs, with buying off, puts the two on a tie (`stock_stacked_square_or_studs`). Likewise the order of equal-area stock
  sizes (`sizes_with`) needs a stock that owns 4 x 4, 8 x 2 and 6 x 2 in one colour. Find such cases with Python mutants
  first (30 of 31 mutants change the fixtures now; the last cannot change a result).
- **Nested dicts in a fixture record are written as `{"pairs": ...}`** by the encoder; keep the inputs of a case flat
  (`below_piece_ids`, `is_flipped`, ...) instead of NamedTuples, which vulture flags when only the encoder reads them.

## Assembly and placement (P5.2)

- **numpy slices clip, C++ indexing throws.** `grid[z:z + h, y:y + d, x:x + w]` in Python silently drops cells past the
  grid; a piece partly outside the grid is valid there. Clip the box the same way (`places_of` in `cell_box.hpp`), and
  build hand-made scenes inside the grid, or the case tests the clipping instead of the scene.
- **Dict order is part of the result.** Tarjan's walk over Python dicts gives bridges and component ids in insertion
  order; an `std::map` or a sorted list passes the small cases and fails after an edit script that removes and adds
  contacts again. Keep the lists ordered as Python's dicts (`ContactList`) and check the graph in list order.
- **clang-tidy 23 on new code:** a reference member (`cppcoreguidelines-avoid-const-or-ref-data-members`) becomes a
  pointer; two neighbouring `std::size_t` or `int` parameters (`bugprone-easily-swappable-parameters`) become a small
  struct (`DropLimits`, `PieceLayer`); `*optional` after a check in another function is
  `bugprone-unchecked-optional-access`: test `has_value()` in the same scope.
- **A switched setting may change only a printed line.** Hidden any colour off on frog changes no piece (the frog's
  hidden cells are all in the base) but drops one line; the Python test compares pieces, counts and lines.

## Joint re-tiling and tie repair (P5.3)

- **`grid().values().begin()` and `.end()` of two temporaries are two different vectors**: a getter that returns an
  `std::optional<Grid3D>` by value makes a new copy on each call. Hold the optional in a local first, then take
  `begin` and `end` from it (the parity test showed "a grid of 56 x 15 x 17 cells cannot hold 28568 values").
- **Set order is part of the result.** Where Python walks a `set` (or `set(frozenset(...))`, which may reorder), copy
  CPython's order (`PythonSet`), check it against CPython, and plant insertion order once: the golden repairs must fail.
- **The golden models may never meet an ordering detail.** Four of the planted defects changed no golden repair; a
  search of 60 seeded scenes with Python mutants found a scene for each but the two that cannot change a result. Store
  those scenes as cases (`SCENES`), with the reason in a comment.
- **clang-tidy 23 nesting counts the function body**: a loop in a loop with an `if` inside is level 4. Loop over the
  studs of a rectangle (`footprint_studs`) instead of two loops, or move the inner loop into a function. The trailing
  commas that clang-tidy wants make clang-format put one field per line, so a function near 30 lines grows past it
  and a file near 600 lines needs another split.
- **Derive what the fixture can derive**: the grid after repair is the input grid without the dropped pieces and with
  the pieces after repair; the writer asserts the rule and the test builds the grid (153 KB less).

## Anchoring, plate merging and the 1x1 clean-up (P5.4)

- **`bugprone-unchecked-optional-access` (tidy 23) sees no check through a container call**: `v.at(i).has_value()`
  followed by `*v.at(i)` is flagged, and so is `v.at(i).value()`. Bind the slot first:
  `if (const std::optional<T>& slot = v.at(i); slot.has_value()) { use(*slot); }`.
- **A Python mutant must run in the module's own namespace.** Exec the mutated source into `module.__dict__`, not into
  a fresh dict copied over it: the functions keep the fresh dict as their globals, so a fixture writer's
  `mock.patch.object(module, ...)` no longer reaches them and every mutant "crashes" (a false catch).
- **Drawn scenes may be too small for some details**: seeded block scenes (a few random rectangles per layer, each of
  one colour, every cell visible) gave the anchoring, merge and clean-up details the golden models and the P5.3 scenes
  never meet (a region of exactly 16 studs, a group of exactly 30 cells, a merge the score refuses).
- **Check a set-order mutant against every input it can get**: `set(a) | set(b)` and `set(b) | set(a)` give the same
  order for the two size lists the anchoring can get (no hash collisions), so that mutant cannot change a result.

## L pieces and accents (P5.5)

- **gcc 13 `-Wdangling-reference` on a range-for over a temporary's member** (`for (... : read().entries())`): the
  temporary dies before the loop, a real bug that clang does not report. Hold the temporary in a local first.
- **A `std::function` with three `int` parameters** trips `bugprone-easily-swappable-parameters` at every lambda that
  implements it: let it take a small struct (`ModelCell{.z, .y, .x}`).
- **A test fixture reader cannot read an empty array entry**: keep the `contains()` check around an optional array
  input rather than passing a default `Json::array()` to `read_rows`.
- **A planted C++ defect that only reorders `PythonSet` insertions changes nothing**: the set iterates in hash order. Plant
  the defect by replacing the set with a plain list instead.

## Gate P5

- **`misc-include-cleaner` does not count a header used only through ADL**: `json.get<std::vector<PlacedBrick>>()`
  needs `itb/core/model_json.hpp` (its `from_json`) and also fails to compile without it, yet clang-tidy 23 calls the
  include unused. Call `itb::from_json(json, piece)` directly; that names the header's function.
- **A designated initializer that names a member must name every later one too** (clang
  `-Wmissing-designated-field-initializers`, an error under clang-tidy 23): write `.stand_grid = std::nullopt`, not a
  member initializer `{}` (that is `readability-redundant-member-init`).
- **Never move out of an object in the same call that changes it**: `f(run_passes(context), std::move(context.grid))`
  may move the grid before `run_passes` runs (the order of function arguments is unspecified); one statement each.
- **A test helper can go stale when a later step adds state**: `write_stock_ledgers` wrote `l_used` empty since P2.2;
  the first golden ledger compared after the L pass (robot owns corner plates) showed it.
- **An options case stores only the changed fields**: a dict becomes `{"pairs": ...}` in the stage-file form, so the
  writer wraps them in a tuple with `_asdict` (written as an object) and the C++ test lays them over
  `write_build_options(BuildOptions{})` with `json::update(changed, true)` (a merge patch would drop `null` values).

## P6.1-P6.3

- **A Python set of tuples sorted by part of the tuple keeps the set's order for ties**: `_bought_sizes` in
  `base_fill.py`. Hash the tuple with `PythonSet` and `python_tuple_hash_of_hashes`; check against `hash((12, 5, (4, 3)))`.
- **`std::optional<std::optional<int>>` converts surprisingly**: assigning an inner optional collapses it; use a small
  struct (`CommonColour{agrees, colour}`).
- **Python's `round(x, 3)` is the decimal nearest the binary value**: print `{:.3f}` and read it back.
- **clang-tidy nesting counts a loop body inside two loops as level 4**: a double loop with an `if` needs `visit_rect`
  (a lambda) or a helper. gtest `EXPECT_*` macros count about 3 to 6 each in cognitive complexity: at most about 4 per test.
- **Two adjacent parameters of one type are flagged** (`bugprone-easily-swappable-parameters`): pass a small struct
  (`Cell`, `SeamRule`) or reorder so the types differ.
- **A struct with a method and public data is flagged** (`misc-non-private-member-variables-in-classes`): make it a
  class or move the method out. Reference members (`cppcoreguidelines-avoid-const-or-ref-data-members`): use pointers.
- **A Python index built at construction is not updated later**: `Stock._by_size` and `Stock._by_color`; C++ scans the
  live map, so results differ only where Python's index is stale (documented, no case has it).

## P6.4

- **"The same hull" is not enough when Python takes the first of equal values**: `np.argmin` over scipy's hull
  edges picks by qhull's order. Compare `ConvexHull(points).equations` bit for bit and in order, on point sets with
  repeated and collinear points (footprints are full of them), not only area and inclusion.
- **qhull's search distances move during the build**: `max_outside` is raised in three places (findhorizon,
  partitionpoint's coplanar branch, the leftovers of partitionall); missing one gives the right hull with another
  order only on rare sets. Test tens of thousands of random sets, not a handful.
- **A merged facet keeps the old hyperplane**: its equation depends on the build's history, so a hull edge cannot be
  recomputed from its two end points.
- **Values through `atan2` / `tan` differ in the last digits between platforms**: store them with 12 digits in the
  fixture and compare with a relative tolerance; integers and values from `+ - * /` stay exact.
- **Regenerating all fixtures on Linux rewrites the Windows-made packs** (`mesh_edits`, `mesh_rotation`, `numeric`,
  `palette_matching`): restore them with `git checkout` and commit only the packs of the step.
- **A Python dict in a fixture is written as `{"pairs": ...}`**: to get a JSON object, use a tuple class with
  `_asdict` that also accepts the pairs back (pickle hands pairs to the constructor in parallel jobs).

## P6.5

- **Python names pieces by identity, C++ by index: keep one list and pass `members`.** A sub-assembly plans its own
  sub-list; with indices into the caller's list every level speaks of the same pieces and the fixture stores indices.
  Anything Python does with `id()` in a dict becomes a `std::map` by index, but a dict that is walked (`floating`,
  groups) must keep its order: use a vector of pairs.
- **A merge rule that never runs hides in the order of a list.** Groups that share a joining piece merge into the unit
  with the lowest index; nothing but an order of joining pieces shows which unit took the others. Planted defects found
  it: a scene with two clamps and three hanging plates, the third under both (`three_parts_two_clamps`), and another
  with a part that overhangs its neighbour on the same join layer (`neighbouring_units`), were missing.
- **Equivalent defects are real: say which cannot act.** `blocked >=` (a built piece cannot start on the same layer
  over the same stud as a unit piece) and "a piece touches itself" (the layer below never holds the piece) change no
  result in a valid build; do not add a case for them.
- **Partial designated initialisers: list every field.** gcc's `-Wmissing-field-initializers` wants all of them, and
  clang-tidy's `readability-redundant-member-init` forbids `{}` member initialisers, so name every field (`.floating =
  {}`) where the struct is built. An initialiser on a member of a type that is still incomplete (`std::vector<SubAssembly>`
  inside `Build`) also breaks clang ("arithmetic on pointer to incomplete type").
- **Recursion (`misc-no-recursion`) becomes a queue of work.** The plan of sub-assemblies of sub-assemblies fills one
  level, queues the builds of its sub-assemblies (pointers into vectors that are complete by then) and goes on; a
  depth-first walk keeps a stack of pointers (children pushed in reverse).
- **Two parameters of one type, or an int and a size_t, are "easily swappable":** pass a small struct with designated
  initialisers (`PieceAtLayer`, `LayerRange`, `UnitPlacement`). A struct with a method and public data is also a finding:
  make the method a free function. Reference members of a class are a finding too (use a pointer or own the data).
- **`std::vector<bool>` is fine for a flag per piece** when the caller reads it by index; the fixture stores it as uint8.
- **Store the part that follows from the rest only where it is cheap.** The kinds to buy per layer are 85 % of a pack
  (frog 10 kB); they follow from the pieces, the stock and the owned flags, so only the golden builds and the scenes
  keep them and the nine option sets keep the plan, the owned flags and the counts.

## Gate P6

- **A parameter named like a namespace hides it**: inside `itb::pipeline`, a parameter `const BaseOptions& base` makes
  `base::add_base(...)` in that function a compile error. Name the parameter `base_options`.
- **`Grid3D::at` is read-only**: to build a grid cell by cell, fill a `std::vector` with `.at(ravel_index(cell, shape))`
  and construct the grid from it.
- **A planted defect must keep the old code used**: with `-Werror` a defect that leaves a variable, parameter or helper
  unused fails to build instead of failing the test. Plant it as `(flag && false) ? new : old` or by changing an
  argument, not by deleting the call.
- **A step that changes nothing on the goldens hides a missed call**: smoothing (majority 4, 2 passes) changes 0 cells
  in robot, frog and bear, so the full build passes without it. Count what a step changes before calling a defect
  "cannot act".

## P7.1

- **A test that normalises line ends cannot see a missing CR.** The expected CSV files are stored with LF (Git), Python
  writes CR LF, so the parity test turns CR LF into LF first. A planted defect "LF instead of CR LF" passed it; the
  unit test caught it. The test now also checks that every LF of the written file follows a CR.
- **Sort ties between a rectangle and an L piece are settled by the order of the list, not by a set.** Python builds the
  rectangle rows first, the L rows after them and sorts stably; check what really decides a tie before replicating a
  hash order (two different rectangles never tie: the key holds every field).
- **`istreambuf_iterator` over an `ifstream` trips GCC's `-Wnull-dereference` at -O3**: read a file with
  `file_size` + `read` (as `golden_build.cpp` does).
- **A defaulted `operator<=>` with `bool` members trips clang-tidy `readability-implicit-bool-conversion`**: use a small
  `enum class` (`Section`, `Shape`), which also names the values.
- **Aggregates with default member initialisers still need every field in a designated initialiser** under
  `-Wmissing-field-initializers`: the tests build a `LegoModel` with one helper (`model_of`).

## Raster (P7.2)
- **A struct with public data and member functions trips `misc-non-private-member-variables-in-classes`**: a settings
  struct stays a pure aggregate (`BoxStyle`), its helpers are free functions (`filled_box_style`, `with_outline`). Same
  for a small box type that wants `width()`: use free functions.
- **Designated initialisers that leave a member out fail `-Wmissing-field-initializers`** (also with default member
  initialisers); the helper functions above avoid the problem.
- **A C callback with two `void *` parameters trips `bugprone-easily-swappable-parameters`** (stb_image_write's output
  function): `// NOLINT(bugprone-easily-swappable-parameters): stb's signature`; the data is read through
  `std::span`, not pointer arithmetic.
- **Reading bytes into `char` needs one `reinterpret_cast`**: `// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): reason`
  on the line above (the NOLINT must be on the line of the cast, or `NEXTLINE`).
- **A function with `for`, `for`, `if` is already at nesting 3 for clang-tidy**: a disc is one loop over `side * side`
  with `index % side` and `index / side`, a drawing loop moves its inner part into a helper.
- **Pillow facts (13.0) that the pixels depend on**: floating-point coordinates are cut toward zero; a thin line is
  drawn from the first end to the second (swapping the ends changes pixels); `ROUND_UP` / `ROUND_DOWN` of its drawing code
  round halves away from zero / toward zero; the fill of a polygon is not "outline + inside" (a horizontal sliver at a
  corner has only the corner pixel); a rectangle border wider than half the box is drawn outside the box;
  `textbbox` ends at the advance rounded to the nearest pixel (not up) or at the ink; `ImageFont.truetype(name, size)` sizes
  the em square, and the ascender line is the ascent rounded up; `joint="curve"` is a pie slice.
- **`clang-tidy --fix --checks='-*,modernize-use-designated-initializers,readability-trailing-comma'` rewrites the
  hundreds of braced initialisers of a new module** (library and tests), then `clang-format -i`; do it before the first
  tidy run. `pip install clang-tidy==23.1.7 clang-format==23.1.5` gives the pinned tools on a machine without them; give
  tidy a compile database made with clang and `-DCMAKE_CXX_SCAN_FOR_MODULES=OFF`.
- **`std::span` has no `.at()`**: `span.subspan(index, 1).front()` in one helper (`corner_at`); a `std::string_view` and a
  vector have `.at()`. `1U << 28` trips `bugprone-signed-bitwise` (the shift count is an `int`): write the number.
- **To fit a rule to a reference, test the candidate against it on thousands of random cases first** (a throw-away script:
  draw with Pillow, draw with the C++ program through a dump tool, compare), and name the cases where it still differs; do
  not tune the rule for the cases of the unit tests.
- **`std::istreambuf_iterator` over an `ifstream` is avoided** (see "clang-tidy (both versions)"): the font is read with
  `file_size` + `read`.

## Views and maps (P7.3)
- **A header finding shows only when tidy sees the header under a path with `/cpp/include/`**: `-Iinclude` (relative) hides
  every finding in the headers (public data in a struct with a method, magic numbers in a default member, an enum that
  could be `std::uint8_t`); give tidy absolute include paths.
- **A struct with public data and a member function trips `misc-non-private-member-variables-in-classes` again**
  (`Projection::face_at`, `MapMarks::is_continuing`, `MapFrame::cell_box`): the function becomes a free function. A class
  with a constructor and private members (`CubeView`, `ViewLayout`, `ScreenBounds`) is the other way.
- **Nesting counts the function body**: `for`, `for`, `if` is level 4. A row or a column goes into a helper
  (`hatch_row`, `add_opaque_pixels_of_row`, `grown_over_row`); a box of eight corners is one loop over a bit mask.
- **A 6th parameter fails `readability-function-size`**: a small struct of the arguments (`LegendArea`, `SubassemblyPiece`)
  beats a NOLINT; two `int`s that are named at every call take `// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): reason`.
- **`std::span` has no `.at()`** (again): one `brick_at` helper that checks the index and returns `subspan(index).front()`.
  `std::from_chars` over a `string_view` is pointer arithmetic for tidy: parse the hex digits with a small function.
- **The 600-line rule applies to tests too**: `layer_map_test.cpp` was 719 lines; the shared legend and helper went into
  `layer_map_pictures.hpp` and the arrow pictures into their own file.
- **A reduced build script without header dependencies reads a mutated header constant as "not caught"**: rebuild fully
  (`FORCE=1`) for every planted defect in a header, and run a neutral change as a control.
- **A concave polygon is the test of a polygon filler**: boxes, parallelograms and diamonds passed 1500 random cases, the
  first L piece failed. Fuzz one concave rectilinear shape (U, L) before trusting a filler.
- **numpy's `matmul` is not bit-reproducible** (BLAS blocking): a projection that is exact in C++ can still differ from
  Python in the last bit, so a picture rule must not depend on a corner sitting on a pixel border.
- **A picture-size fixture must pin the font**: the legend wraps by text width, and Python's `fast_render.font` takes the
  first of DejaVuSans / Arial it finds, so the fixture tool draws with the repository's DejaVuSans.ttf (since P7.5
  Python always does: `assets/fonts`).

- **CI tidies the test files too** (only the magic-number checks are off for them). A gtest `EXPECT_*` adds about 4 to 6
  cognitive complexity, more inside a loop: keep three or fewer per test and none in loops. Move the loop into a helper
  that compares one value (a string, a pair, a vector) or gets one small `expect_*` function per case.

## Step pictures (P7.4)
- **A test file of the `support` style runs nothing without `support.run_tests(globals())` at its end**: under
  `tests/run_all.py` it imports, defines its tests and exits 0. `test_cpp_view_fixtures.py` (P7.3) had no runner and ran
  none of its 5 tests; found when the new fixture test was written next to it. Run a new test file on its own once and
  read its "N passed" line.
- **Record Python's own scenes instead of rebuilding them in the fixture tool**: `step_picture_fixtures.py` wraps
  `fast_render.iso_render` and `Image.save` while the real `generate_*` functions run, so the fixture follows the package.
  `id(image)` is reused after a picture is freed: pop the recorded digest when the picture is saved.
- **Hash only what is drawn**: numpy fades the empty cells too (0 becomes 140), and the C++ scene need not; the digest
  takes the cells, then colour and number of the filled cells only.
- **A branch the golden builds never reach needs its own test**: the fallback of `map_region` (a layer whose map shows
  nothing) is hit by none of robot, frog and bear; a planted margin defect there passed until a synthetic grid with cells
  and no piece was added. Likewise the iso outline colour: sizes and scene digests cannot see it.
- **Check that a planted defect can act**: numpy's float32 fade and the same formula in `double` agree on all 256 channel
  values, so "fade in double" is not a gap (checked in numpy before counting it).
- **`layer < static_cast<int>(shape.layers)` still trips `modernize-use-integer-sign-comparison`**: `std::cmp_less(layer,
  shape.layers)`. `std::optional::value_or(f())` runs `f()` every time: an `if` when `f` is costly or can throw.

## Instruction PDF (P7.5)
- **A type that holds itself trips `misc-no-recursion` even without a recursive function**: a `Flowable` variant with a
  `Table` whose cells hold `std::vector<Flowable>` makes the implicit copy constructors and `std::variant`'s visitors a
  call cycle (40 findings). Give each nesting level its own type (`CellBlock`, `KeptBlock`, `BlockRow`) so the types do
  not nest; mutual recursion between functions (Python's `pages_before_layer` / `_big_subassembly_pages`) becomes a
  stack of work items.
- **GCC 13 false positives in Release**: `-Wmaybe-uninitialized` when a `std::vector` of a large variant grows past a
  `Table` (fill a vector sized up front by index instead of `push_back`), `-Wnull-dereference` for
  `std::vector<std::string>::insert` at the front and for `std::istreambuf_iterator` reads (restructure; read a file
  with `file_size` + `read`).
- **Port a library's drawing commands, not the picture they make**: reportlab draws a split table's `GRID` as a box of
  single line commands plus a line under and over the split (`_splitLineCmds`), which changes the order of the lines on
  the page. A record-for-record comparison found it; "a grid around the part" looked right and was not.
- **Round the reference after it is recorded, not before**: reportlab's `fp_str` writes coordinates with few digits.
  The fixture tool switches it to full precision in every reportlab module that imported it, then rounds both sides
  the same way (0.01 pt), so a difference is a real one and not two roundings.
- **`bugprone-easily-swappable-parameters` for `(int first, int last)`**: pass a small range struct; split a function
  with a `bool` switch (`is_first_part`) into two functions, which also shrinks it under `readability-function-size`.
- **Bytes to a file without `reinterpret_cast`**: `std::ranges::transform(bytes, std::ostreambuf_iterator<char>(file),
  ...)` with `static_cast<char>` per byte.
- **clang-tidy in the cloud container reports findings in untouched files that CI does not** (`misc-include-cleaner`
  for `std::ranges::upper_bound` / `lower_bound`, `bugprone-unchecked-optional-access` in `corner_joins.cpp`): the
  container has only GCC 13's libstdc++, CI's ubuntu-24.04 image also GCC 14's, which clang takes. Judge only the files
  of the step by the local run; CI is the judge of the rest.
- **A tidy build that finds nothing is not proof: run clang-tidy by hand once** (`clang-tidy -p build/linux-tidy
  <file>` on every new file, in parallel with `xargs -P8`). The P7.5 build with ccache printed no finding where CI found
  52 (`readability-trailing-comma`: a multi-line `{...}` list wants a comma after its last element, so
  `clang-format` then puts the closing brace on its own line; also `pro-bounds-avoid-unchecked-container-access` for
  `operator[]` on a span, `bugprone-signed-bitwise` for `unsigned char & unsigned char` (it promotes to `int`: use
  `std::uint32_t`) and `modernize-use-string-view` for a function that returns only literals).
- **Reading a whole file with `std::string(std::istreambuf_iterator<char>(file), {})` fails GCC 13's
  `-Werror=null-dereference`**: use `itb::read_file_text(path, what)` (also in tests).
- **`std::format("{}", 15.0)` gives `15`, Python's `str(15.0)` gives `15.0`**: texts that must equal Python's go through
  `python_float_repr`. A defaults table is only as good as its parity test (`cli_options.json`).
- **`0 in (None, False, [])` is true in Python** (0 == False): test "unset" with `is None`, `is False`, `== []`.
- **The user's choice 2026-12-31: clang-tidy, MSVC and the cross builds are left to CI** (the local run is long): read
  the new code for the known findings above (trailing commas, unchecked `operator[]`, `unsigned char` bit operations)
  and fix what CI reports in the next push.

## P8.2
- **Two string literals in a list with no comma between them are one string**: `bugprone-suspicious-missing-comma`
  fires on long concatenated literals in a braced list. Put a long expected line into its own `const std::string`.
- **GCC's `-Wmissing-field-initializers` applies to designated initializers**: list every field
  (`{.grid = ..., .bricks = ..., .accents = {}, .front = std::nullopt}`), also in tests.
- **A `static const std::vector` at namespace scope can throw before `main`** (`cert-err58-cpp`): use a function or
  build the value where it is used.
- **Python's `read_text` / `splitlines` split at a lone `\r`**: tqdm's progress bar is one log line full of carriage
  returns. Read logs with `read_bytes().decode()` and split at `\n` only.
- **A log comparison finds what a piece comparison cannot**: the accent's size was printed from the plate's
  orientation (1x2 for 2x1) although the pieces were right.
- **The local clang-tidy needs a compile database without C++ module scanning** (`-DCMAKE_EXPORT_COMPILE_COMMANDS=ON
  -DCMAKE_CXX_SCAN_FOR_MODULES=OFF`), or clang reports `@...modmap` errors for every file.

## P8.3
- **ctypes cuts a Windows handle to 32 bits** unless the function's `restype` is `wintypes.HANDLE`: declare `argtypes`
  and `restype` of every kernel32 / ntdll call (`OpenProcess`, `CreateJobObjectW`, `NtResumeProcess`, ...).
- **A child reaped by `os.wait4` must not be waited for again by `Popen`**: set `process.returncode` from the wait
  status (`os.waitstatus_to_exitcode`): its own wait finds no child and reports exit code 0.
- **ruff FBT003**: a literal `True` / `False` as a positional argument (ctypes calls too) needs a named constant.
- **Windows-only code is checked by mypy on Linux** only with `mypy --platform win32 <file>`.
- **A venv's `python.exe` on Windows is a launcher** that starts the real interpreter as its child: measuring the
  process `Popen` started measures the launcher (a few MB). Measure the whole tree: start it suspended
  (`CREATE_SUSPENDED`), put it into a new job object, resume it, read the job's `PeakProcessMemoryUsed`.

## P9.1
- **GCC's `-Wmissing-field-initializers` also fires for designated initializers**: a new member of a result struct
  (`CommandResult::summary`) must be set at every `return {.a = ..., .b = ...}`; one `make_result` helper does it once.
- **`std::string::contains` is C++23**: with C++20 use `find(...) != std::string::npos`.
- **`bugprone-suspicious-stringview-data-usage`**: do not pass `std::string_view::data()` to a C function; keep C
  strings as `const char*` constants.
- **`cppcoreguidelines-pro-bounds-avoid-unchecked-container-access` also covers `json["key"] = ...`**: build the
  `ordered_json` from a braced list (with a trailing comma), read with `.at()`.
- **A `thread_local` result string** is a function-local object (`thread_state()`), because a non-const namespace
  variable is `cppcoreguidelines-avoid-non-const-global-variables`.
- **A shared library links static modules only when they are position independent**: `CMAKE_POSITION_INDEPENDENT_CODE`
  is ON at the top of `cpp/CMakeLists.txt`.
- **`extern "C"` header with `(void)`**: a header also read by C needs `(void)`, which tidy's
  `modernize-redundant-void-arg` rejects in C++; the header carries a `NOLINTNEXTLINE` with the reason.

## P9.2
- **An `internal` Kotlin member is name-mangled** (`build$library_debug`), so a JNI function `Java_..._build` is not
  found: the JNI object keeps its members public (the object itself is `internal`).
- **JNI parameters are fixed**, so three `jstring`s in a row trigger `bugprone-easily-swappable-parameters`: one
  `NOLINTBEGIN` / `NOLINTEND` pair with the reason.
- **Do not use `std::getenv`**: MSVC warns (C4996) and clang-tidy has `concurrency-mt-unsafe`; a setting that the
  caller must pass is an option (`--font-dir`), which also works through the C API and is tested.
- **Compose needs a new `compileSdk`**: `checkDebugAarMetadata` names the minimum (37.1 for Compose 1.13). The minor
  level is written `compileSdk { version = release(37) { minorApiLevel = 2 } }` and the SDK folder is `android-37.2`.
- **The NDK toolchain adds `-g`**: a Release library of this size is 100 MB with it; `-DCMAKE_C_FLAGS=-g0` (and CXX)
  comes after and wins.
- **Gradle 9 needs declared task outputs for generated assets**: a task with a `DirectoryProperty` output goes to
  `variant.sources.assets.addGeneratedSourceDirectory`; a plain `srcDir` of a generated folder fails the implicit
  dependency check.
- **Maven Central answers 429 when many files load at once**: re-run the Gradle command (the cloud shares an address).
- **A Java thread has a small native stack**: the build runs on its own thread with 64 MB.
- **A shared library and a static module of one name collide on Windows**: the DLL's import library `itb_capi.lib` overwrote
  the static `itb_capi.lib` in the same folder (LNK2019 in the unit tests); give the import library its own name
  (`ARCHIVE_OUTPUT_NAME`).
- **CTest runs the tests of one program in parallel**: two tests must not use the same temp folder, each names its own.
- **Check that every new file was copied**: after copying, list the untracked files of the repository and compare them
  with the list of the files written (a forgotten file failed the first CI run with an unresolved reference).

## Dependency bumps (2027-01-01)
- **Freeze the golden files with the Python version of CI (3.12)**: the environment files record `python`; a venv of
  3.13 changed it and would have failed CI. After `--update-golden` the diff must show only the bumped package.
- **A new advisory can have no fixed version**: pip-audit then fails after the bump. Check that the package's function
  is unused, then `--ignore-vuln <id>` with a comment naming the id and when to remove it. Never drop the job.
- **mypy 2.5 `no-any-return`**: scipy / numpy results typed `Any` are returned through a local variable annotated with
  the array type; no `type: ignore` and no rule switched off.
- **Run `ruff format` before judging `ruff check`**: a reformatted line shows as an E501 until formatted.

## iOS package and app (2027-01-01)
- **Swift, Xcode and XcodeGen run on a Mac only**: everything Swift written in the cloud is checked by the first CI run.
  Keep the Swift small and plain, and put everything that can be tested without a Mac into the Python script.
- **A Swift package links one binary**: merge the static modules with `libtool -static` into one library and pack that
  in the XCFramework. Do the merge in the script, not in a CMake custom target: with the Xcode generator
  `$<TARGET_FILE:...>` holds the literal `${EFFECTIVE_PLATFORM_NAME}`, the file is not found and `libtool` fails; the simulator half is built for the architectures of the runner only (x86_64 on Intel), or the
  link of the tests fails on the missing slice.
- **Tests read repository files through `#filePath`**: the simulator reads the Mac's file system, so no fixture is
  copied into a resource bundle.
- **`xcodebuild -list -json` names the scheme of a package**: take `<name>-Package` when it exists, else the library
  product's scheme, instead of guessing.
- **Do not commit an `.xcodeproj`**: XcodeGen makes it from `project.yml`.
- **Foundation writes a `Double` with all its digits**: `0.05` becomes `0.050000000000000003` in `JSONSerialization`; the C++
  parser reads the same double back (the robot fingerprint matches), but a test that compares the JSON text must use
  exact values such as 0.5.

## Android app look (2027-01-01)
- **A `Row` with `SpaceBetween` needs `fillMaxWidth`**: without it the row is as wide as its content and the gap is
  gone (Pieces 392 and Layers 46 read "39246"). Give the columns `weight(1f)`.
- **Log lines talk to the command line**: a warning names `--base`; the app shows the same advice as its Stand switch
  (`WarningText`). A new warning that names an option needs a line there.
- **The C++ pictures have borders made for the PDF** (axis numbers, a title row): the app cuts them off with the
  margins of `elevation.cpp` and `iso_render.cpp`, copied into `AngleView.kt`. Change them together.
- **`no-views` decides the flat views only**: the drawn views (`layers/*_isometric_*.png`) are always written.
- **The cloud has no KVM**: the Android emulator cannot start, so the instrumentation tests and the screens are only
  built there. The Android SDK for Gradle comes from `dl.google.com` (allowed): `cmdline-tools`, then `sdkmanager
  "platforms;android-37.2" "ndk;30.0.16248370" "cmake;3.31.6"`, `ANDROID_HOME=/opt/android-sdk`.

## Gate P9
- **Check the model before the first change, also when a thread is started for you**: the Gate P9 thread was started
  on Sonnet; PLAN 2.6 stopped it before any file changed, and the user switched to Opus.
- **A cloud session without a linked GitHub account cannot read the check runs** of a public repository (`gh api`
  answers 403): the gate records the user's word for CI and names the PRs, as Gates P4 and P8 did.

## P10 Finish
- **Read the licence file of a library at its pinned tag before writing its notice**: the PLAN listed nanoflann as
  BSD-2 and CLI11's copyright years from memory; the files (raw.githubusercontent.com is reachable) gave the exact
  text. The submodules are not checked out in a cloud clone: fetch the one file, do not guess.
- A header comment before the include guard or the own-header include is fine for the checks (`check_source_rules.py`,
  clang-format); add ported-file headers with a script and re-run `check_source_rules.py` (600-line limit).
- **A default build must print no warning** (user, 2027-01-02, first macOS configure): googletest 1.18 does not know the
  compiler ID `AppleClang`, so it used five flag variables it never set and CMake warned five times. `ItbThirdParty.cmake`
  sets them empty before `add_subdirectory` on `AppleClang`. Read the first configure output of every new platform.

## Gate P10
- **A Dependabot submodule bump moves the pin, not the docs**: #84 moved nanoflann from v1.10.0 to 2.1.1 and every
  doc, and the licence text copied at P10, still named v1.10.0. Before writing a version or copying a licence, map the
  submodule commit (`git ls-tree HEAD cpp/third_party/`) to its tag (`git ls-remote --tags <url> | grep <commit>`),
  and when a submodule moves, copy its licence file to `licenses/` again in the same PR.
- **"Tests only" needs the CMake graph, not memory**: nlohmann/json was noted as test-only while `itb::core` and the C
  API link it. Before writing whether a library ships, grep the `DEPENDS` / `target_link_libraries` of `cpp/src` and
  `cpp/apps`.
- **No `<...>` placeholders in user-facing commands** (CLAUDE.md working style): `docs/BUILD_CPP.md` had
  `cpp/build/<preset>`, a redirect in cmd.exe. Write a real preset and say which word to change.
