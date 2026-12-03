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
| R6 | P9.4: bear built on a phone | waiting | | |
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

## Errors and surprises

Short entries (3 lines + the raw log path) for anything worth telling: a parity mismatch and its cause, a
platform-only failure, a check that found a real bug.

- 2026-12-03 P0.2: clang-tidy 23.1.4 failed code that passed 18.1.3 (`#pragma once`, which the plan then required;
  a missing trailing comma). Fix: include guards, plan rule changed, comma added; no check switched off.
  Raw log: `private/reel_material/R2/p02_tidy.log` (Linux GPU machine).
