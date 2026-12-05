# Reel log of the C++ port

Material for Instagram reels about the C++ port (plan: `docs/cpp_port/PLAN.md`, section 7). Every reel and caption
follows the project skill `instagram-reel-image-to-bricks`: first person but accurate, only real numbers from real
output, no GPU model name, the required credits in the caption.

Raw material (logs, recordings, pictures) lives in `private/reel_material/<id>/` (git-ignored). This file only says
what happened, the numbers, and what to record.

## Planned reels

| Id | Trigger | State | Recorded | Posted |
|---|---|---|---|---|
| R1 | Gate P0: five platforms green | waiting | | |
| R2 | Warnings-as-errors catches something | waiting | | |
| R3 | Gate P2: Python and C++ print the same hash | waiting | | |
| R4 | Gate P6: speed, Python vs C++ | waiting | | |
| R5 | Gate P7: first PDF made by C++ | waiting | | |
| R6 | P9.4: bear built on an Android phone | waiting | | |
| R7 | Gate P8: same bear, five platforms, identical pieces | waiting | | |
| R8 | Gate P10: the whole journey | waiting | | |
| R11 | Gate M2: rewritten model matches the original | waiting | | |
| R12 | Gate M5: the model in our C++ on a plain CPU | waiting | | |
| R13 | Gate M8: pictures to instructions on the phone, no server | waiting | | |
| R14 | M6 / M7: fp32 to 4 bits, what the model loses | waiting | | |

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

(none yet)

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
