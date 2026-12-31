# C++ port: deviations from E0

Every place where the C++ port is not identical (E0, PLAN.md 4.2) to the Python reference, why, which tests show it,
and the user's decision. An entry without the user's yes is open: the step that found it waits.

## D1 (accepted by the user 2026-12-08, P2.3d): `gaussian_filter` kernel weights depend on the platform's `exp`

**What.** `scipy.ndimage.gaussian_filter` (1.18.1, `_gaussian_kernel1d`) computes its weights as
`phi = np.exp(-0.5 / sigma**2 * x**2)`, then `phi / phi.sum()`. Everything after that (pairwise sum, division, the
symmetric sums of `NI_Correlate1D`, the boundary extension) is exact IEEE arithmetic that C++ can repeat bit for bit.
The `exp` is not: no standard requires it to be correctly rounded, and the libraries differ in the last bit.

- numpy 2.2.6 on Windows (the reference PC) calls the UCRT `exp` for float64 (`loops_exponent_log.dispatch.c.src`:
  the AVX512F path is compiled out under `_MSC_VER`, SVML is linked on Linux x86-64 only). The UCRT picks one of two
  implementations at run time (FMA3 or not; `_set_FMA3_enable`), so the bits can depend on the CPU.
- On Linux x86-64 with AVX512 (the cloud), numpy uses SVML instead.
- C++ `std::exp` is the UCRT on Windows, glibc on Linux, Apple's libm on macOS / iOS, bionic on Android.

**Measured in the cloud (2026-12-08)** on the 22 857 distinct kernel arguments of 560 sigmas (k / 8 for k = 1..160 and
400 seeded random sigmas in [0.2, 20], truncate 4), against a correctly rounded exp (Python `decimal`, 60 digits):
glibc 2.39 `exp` misses on 11 arguments, numpy 2.5.3 (SVML) on 1036; glibc and numpy differ on 1033. A single missed
`exp` changes the sum and so every weight: with glibc's instead of the correctly rounded weights, 8 of the 560 sigmas
get another kernel, and filtering 4000 values with each of them changes 3925 output elements. Throw-away scripts:
`notes/cpp_port/exp_check_windows.py` (the same count on the Windows PC, UCRT with FMA3 on and off).

**So:** `std::exp` cannot give the same kernel on all five platforms, and probably not always the reference PC's.

**Ways out that were proposed:**
1. A correctly rounded `exp` of our own (for example a port of CORE-MATH `exp`, MIT; a new dependency needs the
   user's yes, PLAN 2.4). Identical on all five C++ platforms; equal to numpy on Windows wherever the UCRT is
   correctly rounded (what the Windows script measures).
2. Kernel weights taken from the caller (or a fixture) instead of computed: exact, but `gaussian_filter` is then not a
   complete port.
3. `std::exp` plus an accepted deviation (tolerance of PLAN 4.2.1: max abs error <= 1e-12 and identical later
   threshold decisions).

**Decision (user, 2026-12-08): way 3.** `std::exp`; tolerance max abs error <= 1e-12 (PLAN 4.2.1); the package does not
call `gaussian_filter`, so no later threshold decision depends on it. The error grows with the values (about 5e-15 of the
largest input in a fuzz of 9000 calls), so the fixture keeps its values below 64.

**Tests that show it:** `NumericFixture.GaussianFilterIsWithin1e12OfScipy` prints `max abs error` (tolerance 1e-12) and
`elements not bit-identical` (info): cloud 7.1e-15 and 84 of 4120 elements (glibc against numpy 2.2.6 on Windows). A
throw-away fuzz of 9000 random calls against scipy run with the same `exp` (glibc): 0 elements not bit-identical, so
everything except the `exp` is an exact copy.

**Fixture check (user's choice 2026-12-08):** the first CI run of `make_stage_fixtures.py --check` failed: the runner's
Linux numpy recorded 5 of the 33 outputs with other last bits than the PC's. `--check` now compares the
`gaussian_filter` output arrays within 1e-12 and every other file byte for byte (`fixture_compare.py`). Proposed and not
taken: weights from a correctly rounded exp in the fixture tool (would keep `--check` byte-exact).

## D2 (accepted by the user 2026-12-20, P3.1b): `rotate_mesh` uses the platform's `sin` and `cos`

**What.** `image_to_bricks.mesh.loading.rotate_mesh` turns the mesh with trimesh's `rotation_matrix`, which takes
`np.sin` and `np.cos` of the angle in radians. Everything around them (`np.deg2rad`, the matrix, the fused products of
`np.dot`, the area-weighted centroid) is exact IEEE arithmetic that C++ repeats bit for bit. The sine and cosine are
not: no standard requires them to be correctly rounded, and the libraries differ in the last bit.

- numpy 2.2.6 on Windows (the reference PC) gives the same bits as Python's `math`, i.e. the UCRT, on all 27 921
  angles checked; 1759 of them are not correctly rounded.
- C++ `std::sin` / `std::cos` are the UCRT on Windows, glibc on Linux, Apple's libm on macOS / iOS, bionic on Android.
  glibc and the UCRT differ on about 1775 of the 27 921 angles. They agree on every multiple of 90 degrees.

**So:** a rotation by an angle that is not a multiple of 90 degrees can differ from numpy by at most 1 ulp of a sine or
cosine, about 1e-14 mm in the vertices. Rotations by multiples of 90 degrees (every golden case: `--rotate-x 90`) are
bit-identical on every platform.

**Decision (user, 2026-12-20, "yes, option 1"):** `std::sin` / `std::cos`; tolerance max abs error <= 1e-9 mm for the
vertices after a rotation by other angles (the fallback of PLAN 4.2.1); 0 (bit-identical) for multiples of 90 degrees.
The other options offered that day were not recorded.

**Tests that show it:** `MeshEditFixture.EveryRotationCaseGivesThePythonVertices` and
`MeshEditFixture.EveryScaleCaseGivesThePythonVertices`: cases whose name starts with `trig_` have the tolerance 1e-9 mm
(the test fails when the prefix and the angles disagree), all others 0 and 0 elements not bit-identical.
`MeshEditFixture.StdSineAndCosineAreWithinAUnitInTheLastPlaceOfNumpys` prints the error of `std::sin` / `std::cos`
against numpy's recorded values (tolerance 1e-15) and the elements not bit-identical (info). The exact part is checked
on its own: `MeshEditFixture.RotationMatricesFromNumpysSineAndCosineAreTrimeshsBitForBit` feeds numpy's recorded sines
and cosines to the matrix builder and compares bit for bit.

**Fixture check:** the trig fixtures are recorded on the PC; another platform's numpy may write other last bits, so
`make_stage_fixtures.py --check` compares the float64 arrays of the `trig_` cases and of `rotation_matrices` within
1e-9 (`fixture_compare.py`), every other file byte for byte.

**Evidence:** `notes/cpp_port/rotate_check_windows.py` on the PC, results in
`notes/cpp_port/rotate_check_windows_result.txt`; archive/STATUS_history.md, section "P3.1b".

## D3 (accepted by the user 2026-12-24, P4.1a): equal distances in the k-d tree of the colour sampling

**What.** `_surface_sampler` / `_colour_batch` of `image_to_bricks/colours/colour_sampling.py` ask scipy's `cKDTree`
(1.18.1) for the 16 triangle centres nearest to each sample point and then take the first candidate with the smallest
closest-point distance. When centres are exactly equally far from the point, cKDTree's answer depends on its own tree:
`build.cxx` splits with `std::nth_element` and `std::partition`, whose element order is not fixed by the standard (it
differs between libstdc++, libc++ and MSVC's STL, and so can differ between the scipy wheels of the platforms), and the
query keeps the first of several equal centres at the 16th place (`d < distance_upper_bound`). Which tied centre is
listed first, and which one gets the last place, is therefore not defined by the algorithm.

**C++:** `itb::colours::NearestTriangleFinder` (nanoflann) returns the 16 nearest centres ordered by squared distance and,
for equal distances, by proxy number, on every platform. The squared distance is computed as cKDTree computes it (the
three squared differences added from x to z), so the distances themselves are identical; only the order of equal
ones can differ from cKDTree's. nanoflann alone keeps whichever tied centre its tree reaches first, so the finder
first finds the 16th distance and then every centre up to it (a radius search with a slack far above the rounding of
nanoflann's distance to a box) and sorts those.

**Measured (cloud, pinned numpy 2.2.6, scipy 1.18.1, trimesh 5.2.2, 2026-12-24):** on the face sample points of the
golden models, robot has 23 points with equal distances among its 16 candidates and 5 at the 16th place; cKDTree's
lists hold another set than D3's for 2 of 1484 points and another order for 19 (frog: 0 and 1 of 1972, bear: 0 of
2064). The closest-point distances of the candidates tie at the minimum for 255 (robot), 256 (frog) and 410 (bear)
points (triangles sharing an edge or a corner). Still the sampled RGB of every surface cell is the same whether ties are
ordered by cKDTree, by lowest proxy number or by highest proxy number: all three golden models use vertex colours, and
a point on a shared edge blends the same vertices either way. A textured mesh could differ at a UV seam.

**Decision (user, 2026-12-24, decision card "nanoflann, ties by index (D3)"):** nanoflann with the order above. Not
taken: an exact cKDTree replica (its build copied, with MSVC's `nth_element` and `partition` to match the PC's scipy;
about 300 more lines, and still not the Linux or macOS scipy).

**Tests that show it:** `ColourSamplingFixture.EveryCaseGivesPythonsResult`, cases `candidates_*`: the fixture writer
(`colour_sampling_fixtures.py`) records the D3 order, computed by brute force in numpy, and fails unless cKDTree finds
the same squared distances; the C++ lists must equal it (`lists differing` 0). The lattice case has equal distances
inside the 16 and at the 16th place (`test_cpp_colour_sampling_fixtures.py`), and ordering ties by the highest number
fails it. Closest points, barycentric weights and (P4.1b) colours are compared bit for bit, with no tolerance.
P4.1b (2026-12-24): `SurfaceColourFixture.GoldenBuildsSampleTheColoursOfPython` compares the sampled RGB of robot,
frog and bear (recorded through `_sample_surface_rgb`) cell by cell: 0 differing. The synthetic sampling cases
(`surface_colour_fixtures.py`) fail to record unless cKDTree's candidate lists equal the D3 lists for every face point,
so their colours do not depend on the tie order.

## D4 (accepted by the user 2026-12-24, P4.2): CIEDE2000 distances within 1e-5

**What.** `ciede2000` of `image_to_bricks/colours/palette_matching.py` computes in float32 with numpy's float32
`sin`, `cos`, `exp`, `arctan2`, `hypot` and `** 7`. On x86-64 numpy runs its own SIMD loops for some of these and, on
Linux with AVX-512, Intel SVML for `arctan2` and `power` (`PORTABLE_NUMERICS.md`): neither is correctly rounded, and
both differ from the platform's libm and from numpy on a CPU without AVX2. So the last bits of a distance depend on the
CPU and OS that run Python.

**C++:** `itb::colours::ciede2000` follows Python's operation order in float32 with `std::` float functions (the
platform's libm). Everything else in the palette step is E0: `nearest_colour_id` takes the first of the smallest
distances, as `np.argmin` does, and the ids it gives are compared exactly.

**Measured (cloud, AVX-512, numpy of `requirements.in`, 2026-12-24):** of 5.6 million distances (200 000 colours
against the palette), 1 206 954 are not bit-identical to numpy, largest relative error 1.48e-5; the nearest id differs
for 0 of the 200 000 colours. With numpy's SIMD loops off (`NPY_DISABLE_CPU_FEATURES`) all 5.6 million are identical,
so the C++ formula is numpy's scalar path.

**Decision (user, 2026-12-24, decision card "Fix Python, accept D4"):** the distances are compared with the metric
"max error / max(1, distance)" and tolerance 1e-5 (first 1e-4; tightened the same day at the user's request "as
strict as possible": numpy's SIMD and scalar paths differ by at most 2.8e-6 on the fixture cases, the same as C++); palette ids, k-means labels and every colour grid stay E0. The same
card changed Python where an exact result was possible: `enhance_colors` raises L* to 0.85 in float64 and rounds to
float32 (`_float32_power`), and `cluster_to_lego` sorts the group sizes with `kind="stable"`. Not taken: copying SVML
(not portable, and wrong for numpy without AVX-512), or computing CIEDE2000 in float64 in Python (changes the
reference and still uses libm).

**Tests that show it:** `PaletteFixture.EveryCaseGivesPythonsResult`, cases `ciede2000_*`: metric "max error /
max(1, distance)" <= 1e-5 (measured up to 2.8e-6) and an info line "values not bit-identical"; the cases
`nearest_*` (6 cases, ids differing 0) and the golden `cluster_to_lego` grids of robot, frog, bear and textured_robot
(`PaletteFixture.GoldenBuildsEnhanceAndGroupTheColoursAsPython`, cells differing 0) show that the ids do not change.
A colour exactly halfway between two palette colours could still pick another id on another platform; no fixture or
golden build has one.
The fixture check (`fixture_compare.py`, used by `make_stage_fixtures.py --check` and `test_cpp_palette_fixtures.py`)
accepts the recorded `ciede2000_*` distances within the same 1e-5 relative, because Windows numpy writes other last
bits than Linux numpy (found on the first Windows CI run, 2026-12-24).
