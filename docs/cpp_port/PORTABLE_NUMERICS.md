# Portable numerics: Python operations whose results depend on the CPU or the OS

_Written 2026-12-24 (P4.2) at the user's request: a list of the Python, numpy, SciPy, OpenCV and OpenBLAS operations
that the C++ port found to give other bits on another CPU or OS, and what to write instead so that every platform (and
the C++ port) gets the same result. Versions are the pins of `requirements.in`. Add a line whenever a step finds a new
one. Details of each finding: the step's section in `archive/STATUS_history.md` and `CHECK_LESSONS.md`._

## How to use this list

- Before writing pipeline code that must be bit-exact, check each operation against the table.
- To test a suspicion, run the code twice: once normally and once with
  `NPY_DISABLE_CPU_FEATURES="AVX512F AVX512CD AVX512_SKX AVX512_CLX AVX512_CNL AVX512_ICL AVX2 FMA3"` (numpy's own
  SIMD loops off) or `OPENBLAS_CORETYPE=Nehalem` (an older OpenBLAS kernel). Any difference means the result depends
  on the CPU. `make_stage_fixtures.py --check` under both kernels is the project's standing check.
- A result that only feeds a comparison with a wide margin, or a value rounded to whole numbers, can still flip when
  its last bit changes. Random test inputs rarely show it: plant the defect and build an input that sits on the edge
  (`CHECK_LESSONS.md`, P4.1b).

## Depends on the CPU

| Operation | What differs | Found | Write instead |
| --- | --- | --- | --- |
| `a @ b`, `np.dot`, `np.matmul`, `np.einsum` with BLAS, `np.linalg.*` of float64 | OpenBLAS picks a kernel per CPU (SkylakeX / AVX-512, Haswell, Zen, Nehalem, ...); kernels add the products in other orders and some use FMA | P4.1b: `uv.T @ bary` gave the left-to-right sum in 77 % of cases under SkylakeX, 100 % under the others; P3 mesh fixtures differ under Nehalem and Sandybridge | An explicit sum in a fixed order: `(a0 * b0 + a1 * b1) + a2 * b2` on columns (`colour_sampling.py` `_sum_of_products`) |
| float32 `np.sin`, `np.cos`, `np.exp`, `np.log` | numpy's own SIMD loops (AVX2 / AVX-512) give other last bits than the scalar loop and libm | P4.2 | Compute in float64 and round once to float32 if the inputs allow it; otherwise accept a tolerance (D4) |
| float32 `np.arctan2`, `np.power` / `**` with a non-integer exponent | numpy on Linux x86-64 calls Intel SVML on AVX-512 CPUs: not correctly rounded | P4.2: `** 0.85` missed the correctly rounded float32 for 3184 of 16 331 L values (143 of the 2^24 enhanced colours changed); Windows numpy (no SVML) was exact for all of them | `(x.astype(np.float64) ** np.float64(e)).astype(np.float32)` (`palette_matching.py` `_float32_power`): a float64 power rounded to float32 matched the correctly rounded value for every value tested |
| `np.argsort`, `np.sort` with the default `kind` (quicksort) | With AVX2 / AVX-512 numpy uses a SIMD sort (x86-simd-sort) that orders equal keys differently from the scalar introsort | P4.2: 1283 of 2000 random cases ordered ties differently than without AVX2; `cluster_to_lego`'s colour limit then kept other colours | `kind="stable"` wherever equal keys can occur and their order matters (equal keys keep their original order on every CPU) |
| `np.linalg.norm` of a float32 vector | OpenBLAS `snrm2` / `sdot` | P4.2: float products, double sum, rounded to float32: the same under every kernel tested (default, Nehalem, Haswell, SkylakeX, Zen, Sandybridge) | Safe so far; the C++ port copies the double sum. Recheck if the vector length or dtype changes |
| `cv2.cvtColor` (Lab) on an image more than one pixel wide | OpenCV's SIMD loop handles 8 pixels at a time with other bits than its scalar loop | P2.5 | Keep the one-pixel shape (`reshape(-1, 1, 3)`), which runs the scalar loop on every CPU |
| `cv::sum` of 2^18 or more values (and other OpenCV reductions) | Split over threads, so the order of the additions depends on the thread count | P4.2 (OpenCV source) | Stay below 2^18 values or sum in numpy / Python in a fixed order |

## Depends on the OS (the C library or the wheel's compiler)

| Operation | What differs | Found | Write instead |
| --- | --- | --- | --- |
| float64 `np.exp`, `np.sin`, `np.cos`, `math.exp`, ... | The platform's libm (glibc on Linux, UCRT on Windows, Apple's on macOS) is not correctly rounded everywhere | D1 (`gaussian_filter` weights), D2 (`rotate_mesh`) | Avoid them where bits matter; when not possible, accept a documented deviation with a tolerance |
| `x ** y` (float64) and `math.pow` | The platform's `pow`; glibc is correctly rounded, others not always | P2.4 (`area ** 1.5`, checked on every CI platform) | Integer powers by multiplication; `x ** 1.5` as `sqrt(x ** 3)` when x ** 3 is exact |
| float32 `np.hypot` | The platform's `hypotf` | Not measured | Prefer `np.sqrt(a * a + b * b)` in a fixed order if bits matter |
| float64 `np.hypot` (`fur_ovals.band_index`) | The platform's `hypot`; a radius exactly on a band edge (6440 of 4 034 400 cells of boxes up to 40 x 40 with 1-6 bands) changes band with a 1-ulp error | P4.3c | Exact integer arithmetic: doubled offsets and sizes, squared radii compared as integers, `math.isqrt` for the band |
| SciPy `cKDTree` with equal distances | The tree build uses `std::nth_element` / `std::partition`, whose order differs between libstdc++, libc++ and MSVC | D3 | Do not depend on which of several equally near points comes first; break ties explicitly (by index) |

## Fixture inputs (tests)

- `np.random.standard_normal`, `normal`, `exponential`, `gamma` and other draws that call `exp`, `log` or `pow` give
  other last bits on other OSes. Draw integers (`randint`) and scale them by a power of two with `np.ldexp`: the values
  are exact binary fractions, the same everywhere.
- `RandomState.uniform` and `random.random` are exact (53-bit integers scaled by 2^-53) and portable.

## Safe patterns

- Left-to-right sums written out, or `np.sum` over an axis of length 3 or less (no pairwise blocking).
- `+`, `-`, `*`, `/`, `np.sqrt`, `np.floor`, `np.rint`, `np.clip` and comparisons: IEEE requires correctly rounded
  results, the same on every CPU and OS (numpy uses no FMA for them).
- Powers: integer exponents as products (`x * x`); other float32 powers in float64, rounded once.
- Sorting: `kind="stable"`; `np.lexsort` is stable; the sorted values of `np.unique` do not depend on the order of
  equal keys.
- Long float sums (`np.sum`, `np.mean` of many values): numpy uses pairwise summation in blocks, the same on every CPU
  we tested, but not a left-to-right sum; the C++ port must copy the blocks or the code must sum in a fixed order.
- In C++: `-ffp-contract=off` (no fused multiply-add) and `/fp:precise` on MSVC, set by `cpp/cmake/ItbFloatingPoint.cmake`.
