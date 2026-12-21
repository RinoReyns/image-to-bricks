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
`notes/cpp_port/rotate_check_windows_result.txt`; STATUS.md, section "P3.1b".
