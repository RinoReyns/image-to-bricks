# Reel log of the C++ port

Material for Instagram reels about the C++ port (plan: `docs/cpp_port/PLAN.md`, section 7). Every reel and caption
follows the project skill `instagram-reel-image-to-bricks`: first person but accurate, only real numbers from real
output, no GPU model name, the required credits in the caption.

Raw material (logs, recordings, pictures) lives in `private/reel_material/<id>/` (git-ignored). This file only says
what happened, the numbers, and what to record.

## Planned reels

| Id | Trigger | State | Recorded | Posted |
|---|---|---|---|---|
| R1 | Gate P0: five platforms green | skipped | | |
| R2 | Warnings-as-errors catches something | skipped | | |
| R3 | Gate P2: Python and C++ print the same hash | ready to record (2026-12-19) | | |
| R4 | Gate P6: speed, Python vs C++ | waiting | | |
| R5 | Gate P7: first PDF made by C++ | waiting | | |
| R6 | P9.4: bear built on an Android phone | waiting | | |
| R7 | Gate P8: same bear, five platforms, identical pieces | waiting | | |
| R8 | Gate P10: the whole journey | waiting | | |
| R11 | Gate M2: rewritten model matches the original | waiting | | |
| R12 | Gate M5: the model in our C++ on a plain CPU | waiting | | |
| R13 | Gate M8: pictures to instructions on the phone, no server | waiting | | |
| R14 | M6 / M7: fp32 to 4 bits, what the model loses | waiting | | |

R1 and R2 skipped (user's decision 2026-12-05): they only show that the setup works, no value for viewers. Their
material stays here and can be reused in a later reel (R7, R8).

## Entry template (copy for each reel moment)

```
### <date> <reel id or "error"> <one-line title>
- Step: <P?.?> | Commit: <hash>
- What happened: <1-2 sentences>
- Real numbers: <counts, times, hashes, copied from the output>
- Raw material: private/reel_material/<id>/<files>
- To record (user): <exact commands for a portrait terminal: PS1='$ ', clear, new --outdir, `time` around builds>
- On-screen text idea: <short>
- Caption draft: <optional, follow the skill's caption recipe>
```

## Entries

### 2026-12-05 R2 The P0 "checks bite" test: three mistakes planted on purpose
- Step: P0 checks bite | Commit: none (throw-away clone of `main` `8825762`)
- What happened: an unused variable, a `double` -> `int` narrowing and a function with 6 parameters were planted in
  `cpp/src/core/consts.cpp`. The first two failed both compilers and clang-tidy, the third only clang-tidy.
- Real numbers: unused variable and narrowing fail linux-gcc, linux-clang and linux-tidy; 6 parameters fail linux-tidy
  only (`readability-function-size`, threshold 5). g++ 13.3.0, clang++ and clang-tidy 18.1.3 (not the pinned 23.1.6);
  no MSVC run.
- Raw material: `private/reel_material/R2/p0_checks_bite.log`
- To record (user): nothing (R2 skipped).
- On-screen text idea: "I broke my own code on purpose. Would the checks notice?"
- Caption draft: say that the errors were planted on purpose (PLAN.md 7.1); follow the skill's caption recipe.

### 2026-12-19 R3 Python and C++ give the same answer for all 16 777 216 colours
- Step: Gate P2 | Commit: `main` `7698991` + the Gate P2 PR (branch `cpp/gate-p2`: the C++ test prints its hash)
- What happened: the package turns colours into Lab with OpenCV's `cvtColor`. Python hashes the Lab of every whole
  RGB colour (256^3 = 16 777 216); the C++ port hashes its own Lab of the same colours, compares with the hash Python
  recorded, and prints it. Same hex string, bit for bit, on Windows, Linux, macOS, Android and iOS (CI).
- Real numbers (cloud, linux-gcc Release, 2026-12-19): both print
  `816e0c9b73e351350b449bab2d5d1d745b1f4089c283487be4528ed53ff306f2`; Python about 2 s, the C++ test about 3 s (it also
  builds OpenCV's Lab table from OpenCV's own soft float maths first). Re-time on the PC when filming.
- Raw material: `private/reel_material/R3/cloud_run.log`
- To record (user): Git Bash in the repo root, after building `windows-msvc` Release from the Gate P2 branch
  (`cd cpp`, `cmake --preset windows-msvc`, `cmake --build --preset windows-msvc`, `cd ..`); split the terminal, left pane:
  ```
  PS1='$ '; source .venv/Scripts/activate; clear
  time python -c "import sys; sys.path.insert(0, 'cpp/tools'); from parity.colour_fixtures import COLOUR_TABLES, lab_table_sha256; print('Python sha256 of the RGB->Lab table:', lab_table_sha256(COLOUR_TABLES[0]))"
  ```
  right pane:
  ```
  PS1='$ '; clear
  time cpp/build/windows-msvc/test_programs/Release/itb_parity_tests.exe --gtest_filter=ColourFixture.RgbToLabOfEveryWholeColourHasPythonsSha256
  ```
- On-screen text idea: "16,777,216 colours. Python vs my C++ port. Same hash."
- Caption draft: say that C++ reproduces OpenCV's colour conversion of the package (ported OpenCV code, Apache-2.0,
  credited) and that the hash covers every 8-bit RGB colour; follow the skill's caption recipe.

## Potential reel subjects

Ideas that are not scheduled yet. Pick one up on its own or as part of a planned reel.

### 2026-12-03 R2 (second beat) A newer checker rejected my own rule
- Step: P0.2 | Commit before the fix: `36efae1` (replaced by a force-push; local history of the Linux GPU machine)
- What happened: code that passed clang-tidy 18.1.3 failed the pinned 23.1.4, partly because the plan itself required
  `#pragma once`. The rule changed to include guards; no check was switched off.
- Real numbers: 2 findings (`portability-avoid-pragma-once`, `readability-trailing-comma`), 4 error lines (both
  reported while checking 2 files); after the fix 0 errors and 10/10 tests.
- Raw material: `private/reel_material/R2/p02_tidy.log` and `p02_tidy_fixed.log` (not confirmed saved; `/tmp` may be
  cleared). To recreate the failing log, on the Linux machine from the repo root with `.venv` active:
  ```
  git branch reel/p02-before 36efae1
  mkdir -p private/reel_material/R2
  git worktree add /tmp/p02_before reel/p02-before
  git -C /tmp/p02_before submodule update --init
  cd /tmp/p02_before/cpp
  cmake --preset linux-tidy
  cmake --build --preset linux-tidy -- -k 0 2>&1 | tee ~/Repos/image-to-bricks/private/reel_material/R2/p02_tidy.log
  ```
- To record (user): portrait terminal, `PS1='$ '`, `clear`, then the last command above (the build is meant to fail).
  Afterwards: `cd ~/Repos/image-to-bricks && git worktree remove --force /tmp/p02_before`
- On-screen text idea: "I upgraded the checker. It disagreed with my own rule."

## Errors and surprises

Short entries (3 lines + the raw log path) for anything worth telling: a parity mismatch and its cause, a
platform-only failure, a check that found a real bug.

- 2026-12-03 P0.2: clang-tidy 23.1.4 failed code that passed 18.1.3 (`#pragma once`, which the plan then required;
  a missing trailing comma). Fix: include guards, plan rule changed, comma added; no check switched off.
  Raw log: `private/reel_material/R2/p02_tidy.log` (Linux GPU machine).
- 2026-12-03 P0.4: Dependabot proposed a googletest "bump" from v1.18.0 back to v1.14.0: googletest tags newer releases
  off its default branch, where Dependabot does not look. Fix: googletest ignored in `dependabot.yml`, updated by hand.
  Raw material: the branch `dependabot/submodules/cpp/third_party/googletest-f8d7d77` (screenshot before closing it).
- 2026-12-05 P0.6: the planned iOS 15.0 target could not take `std::format`: Apple's libc++ has floating-point
  `std::to_chars` only from iOS 16.3. Found in the libc++ headers before the first build; target raised to 16.3.
  No raw log (nothing was built for 15.0): do not show it as a build error.
- 2026-12-05 P0.7: the GLB reader the plan chose, cgltf 1.15 (newest release), has published CVEs and no fixed release.
  Fix: its affected functions are not called, our own bounds checks instead, with a test for an overflowing vertex
  count. No raw log (found by a web search before the code was written).
- 2026-12-06 P2.3a: the seeded parity fixture of the numpy sum came out different on Windows than on Linux, although
  the seed was the same: the random inputs went through `standard_normal` and `np.power`, which use the platform's
  log / exp. Fix: inputs from integer draws and `np.ldexp` only (exact everywhere). No raw log (`--check` output in the
  chat).
- 2026-12-06 P2.3a: with identical inputs, numpy 2.2.6 (pinned, PC) and numpy 2.5.3 (cloud) gave different bits for
  `np.sum` of 8193 and 20011 values: 2.2 runs the reduction in chunks of 8192 values (its buffer size), 2.5 sums the
  whole array pairwise. The C++ copy now chunks like the pinned 2.2. A nice "same function, different last bits" story.
  No raw log (Windows `--check` output and the cloud comparison in the chat).
- 2026-12-08 P2.3d: the first numeric replica that cannot be bit-identical: scipy's Gaussian weights come from `exp`, and
  `exp` is not the same everywhere (numpy on Windows = the UCRT, on Linux with AVX512 = Intel's SVML; even glibc misses the
  correctly rounded value on 11 of 22 857 kernel arguments). One last-bit difference changes every weight. The user
  accepted 1e-12 (DEVIATIONS.md D1). No raw log (cloud measurements in the chat).
- 2026-12-08 P2.4: a hidden platform dependence in one line of Python: `area ** 1.5` calls the C library's `pow`, which
  is not always correctly rounded (glibc misses from area 1335 on). C++ computes `sqrt(area^3)` instead: the cube is an
  exact integer and IEEE `sqrt` is correctly rounded, so it is exact everywhere. No raw log (cloud check in the chat).
- 2026-12-13 P2.5b: the same OpenCV call gives other last bits depending on the image's shape: Lab->RGB of 2^24 colours
  as an image one pixel wide vs 4096 wide differs on 9 265 916 colours (scalar vs SIMD loop). The port follows the
  package's one-pixel shape, and a Python test guards that shape. Also: a `<=` changed to `<` at one threshold passed
  16.7 million hashed colours and a million random samples; only 360 hand-picked edge values caught it. No raw log
  (cloud checks in the chat).
