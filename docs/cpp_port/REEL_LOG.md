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
| R4 | Gate P6: speed, Python vs C++ | merged into R5 (user, 2026-12-27); numbers and draft below | | |
| R5 | Gate P7: first PDF made by C++ (+ speed, from R4) | material ready (2026-12-30, Gate P7 passed) | | |
| R6 | P9.4: bear built on an Android phone | waiting | | |
| R7 | Gate P8: same bear, five platforms, identical pieces | waiting | | |
| R8 | Gate P10: the whole journey | material ready (2027-01-02, Gate P10 passed); needs the R6 clip | | |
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

### 2026-12-27 R4 How much faster is C++? Same three builds: Python 23.5 s, C++ 2.5 s
- Decision (user, 2026-12-27): no separate R4 reel. A race plus "test passed" and a byte compare is not interesting
  and proves nothing a viewer can see. Use this entry as material for R5: same PDF pages from Python and C++ side by
  side, then the speed number measured again with the C++ outputs on (use `time_cpp.ps1` / `time_python.ps1`, then
  update the table). The shot list below is a draft of the discarded race; reuse only what fits.
- Step: Gate P6 | Commit: `main` after the Gate P6 PR (the C++ side is the `FullBuildFixture` of that gate)
- What happened: robot, frog and bear (the golden settings of `tests/fixtures/public/golden_cases.json`) were timed on
  the user's Windows PC, 3 runs per side, no new code. The C++ model file of each build is byte for byte the Python one
  (Gate P6), so both sides build the same pieces.
- Real numbers (user's PC, Release build of preset `windows-msvc`; raw output `private/reel_material/R4/timing_output.log`):

  | Run | Python robot | Python frog | Python bear | Python total | C++ all three (wall) | C++ (gtest "ms total") |
  |---|---|---|---|---|---|---|
  | 1 | 9.90 s | 8.16 s | 7.52 s | 25.58 s | 2.540 s | 2516 ms |
  | 2 | 7.65 s | 8.19 s | 7.58 s | 23.42 s | 2.522 s | 2500 ms |
  | 3 | 7.60 s | 8.22 s | 7.65 s | 23.47 s | 2.506 s | 2489 ms |
  | **median** | 7.65 s | 8.19 s | 7.58 s | **23.47 s** | **2.522 s** | 2500 ms |

  Median Python 23.47 s / median C++ 2.522 s = **9.3 times faster** (rounded down to "9x" in short texts). Run 1 of
  Python is the cold one (robot 9.9 s); the median ignores it. C++ is one test that builds all three, so there are no
  per-case C++ times and no per-case factor (do not state one).
- What each side includes (say this in the caption or the pinned comment, the comparison must be honest):
  - Python: three separate processes (interpreter start and imports three times); load the GLB, voxelise, colour,
    pack, base, the later analysis, and the output files of `model_to_bricks.py` (`--save-model` model file, CSVs, the
    console output with its progress bar). Without `--pdf`, without pictures (`--no-views`).
  - C++: one process, one start-up; the same build up to the finished model (`itb::pipeline::build_model`), then the
    model file text, which the test compares with the recorded one, and the stock ledger; reading the recorded data
    for that compare is part of the 2.5 s too. No CSV, no PDF, no pictures, no console report yet (P7).
  - So it is not a perfect like-for-like: C++ does less output, Python does the output work and starts three times. I
    did not profile Python, so I cannot say how much of its time is start-up or writing files. P7 adds the C++
    outputs and the factor will drop; R5 or a later reel can re-time it. Never call 9.3x "the speed of the whole
    tool".
- Raw material: `private/reel_material/R4/timing_output.log`, the scripts `time_cpp.ps1`, `time_python.ps1`,
  `bear_pdf.ps1` (same folder).
- To record (user): two takes on the same PC, nothing else running, back to back, then put them side by side in the
  editor, both starting at the frame where Enter is pressed. Say so in the caption ("two takes, same PC").
  - Windows Terminal, dark scheme (One Half Dark), font Cascadia Mono 20 pt, window about 56 columns x 38 rows (portrait),
    one window per take. Hide your user name: `function prompt { '$ ' }` then `cls`. Do not show a GPU name.
  - Screen recording: OBS Studio (window capture of the terminal) or Win+G, 1080 p, 30 fps, MP4, no cursor, no
    notifications (Focus assist on). Start recording, wait 1 s, type the command (typing may be cut or sped up), press
    Enter, let it end, keep 2 s after the last line.
  - Warm-up once without recording (`-Runs 1`), then take 1 (right pane, C++):
    `powershell -NoProfile -ExecutionPolicy Bypass -File private\reel_material\R4\time_cpp.ps1 -Runs 1`
  - Take 2 (left pane, Python; a NEW prefix for every try, folders must not exist):
    `powershell -NoProfile -ExecutionPolicy Bypass -File private\reel_material\R4\time_python.ps1 -Runs 1 -Prefix out_r4_rec1_`
  - Payoff picture: the finished bear from a normal Python build with the PDF (new folder each time):
    `powershell -NoProfile -ExecutionPolicy Bypass -File private\reel_material\R4\bear_pdf.ps1 -Outdir out_r4_bear_pdf1`
    and take the PDF's cover page from `out_r4_bear_pdf1\bricks\`. The picture is Python's PDF; C++ writes none yet,
    so the text says "same pieces", not "C++ made this PDF".
- Reel (9:16, 1080x1920, 30 fps, about 28 s, one message: "C++ builds the same LEGO bear 9x faster"). Text above y =
  1650. Nothing is sped up after Enter; the clocks are real (stopwatch started at Enter in the editor, checked
  against the printed times). Panes: Python left, C++ right, each about 510 px wide, y 330 to 1450; clock pill under
  each pane.

  | Time | Shot | On-screen text |
  |---|---|---|
  | 0.0-2.0 s | Hook: the race is already running (both Enter frames at 0:00), huge number on top | "9x faster" (big), under it "Python vs my C++ port. Same 3 LEGO builds." |
  | 2.0-2.6 s | Race, clocks running | top: "Same PC. Same pieces. Real clock." |
  | about 2.5 s | C++ pane prints PASSED, its clock stops | right pill: "C++: all 3 done 2.5 s" (green) |
  | 2.6-24 s | Python keeps going: robot, frog, bear lines appear; the C++ pane stays still | left pill: running clock; small lines "robot done", "frog done", "bear done" at the real moments (about 7.7 s, 15.8 s, 23.5 s) |
  | about 23.5 s | Python prints "total" | left pill: "Python: 23.5 s" (red) |
  | 24-28 s | Payoff: the finished bear (PDF cover) with a small card | "Same bear. Same pieces." and "Median of 3 runs: 23.5 s vs 2.5 s" and "C++ has no PDF or pictures yet" |
- Cover frame: the finished bear on the left third, the big "9x" (white on dark, tight crop) and under it
  "Python 23.5 s | C++ 2.5 s". The same frame as the first 2 s of the reel.
- Alt text: "Two terminals side by side building the same three LEGO models from 3D files: the C++ one finishes in 2.5
  seconds, the Python one in 23.5 seconds, then a finished LEGO bear."
- Caption draft (skill recipe; edit the numbers only if the recorded takes show others):
  > I created a tool that turns a photo into LEGO build instructions (photo to LEGO, custom LEGO MOC, a building guide
  > with every layer drawn and a parts list), and I am porting its brick step from Python to C++. Same three builds
  > (robot, frog, bear), same pieces, same PC: Python 23.5 s, C++ 2.5 s, about 9x faster (median of 3 runs, two takes
  > side by side, nothing sped up). Fair warning: the C++ side does not write the PDF or the pictures yet, so the gap
  > will shrink when it does. Which part should I race next?
  >
  > Built with DINOv3.
  > 3D shape from TRELLIS.2 (Microsoft, MIT licence).
  > Not affiliated with the LEGO Group. LEGO is a trademark of the LEGO Group.
  >
  > #lego #moc #legoinstructions
  The two model credits are the skill's "always" lines; this reel uses the committed test GLB figures, so drop them
  only if you decide so.
- On-screen text idea (short): "9x faster" / "Same pieces. Same PC." / "Nothing sped up."

### 2026-12-30 R5 First LEGO instructions made by C++: the bear's PDF, Python and C++ side by side
- Step: Gate P7 | Commit: branch `cpp/gate-p7` (on `main` `3822cbd`)
- What happened: `cpp/tools/parity/side_by_side.py bear` builds the golden bear with Python (`model_to_bricks.py`)
  and with C++ (`itb_golden_outputs`, the whole build plus every P7 output), then renders both PDFs page by page with
  PDFium. Same 64 pages, the same text on every page, the same 145 pictures in the same sizes; the inventory CSV is
  byte for byte the same. The pixels differ only in the letters (another font rasteriser) and the soft edges of the
  table lines.
- Real numbers: user's PC, one run (`summary.txt`, MSVC Release, wall clock with process start): bear Python 9.0 s,
  C++ 3.7 s. Cloud, one run (Linux): bear Python 8.7 s, C++ 2.8 s;
  robot 7.1 s / 1.7 s; frog 8.4 s / 3.9 s (robot and frog without `--pdf`). Not for the reel: re-time on the PC with
  `time_cpp.ps1` / `time_python.ps1` (R4) changed to run `itb_golden_outputs` (the C++ side now writes the CSVs, all
  pictures and the PDF, so the like-for-like note of R4 changes: both sides now write the outputs; Python still does
  its stability CSV, model file and run log on top, and starts its interpreter per build).
- Raw material: the review folder of the user's run (`private/reel_material/R5/`: copy `index.html`, `review/` and the
  two PDFs there); `summary.txt` has the numbers.
- Idea check: (1) yes, two PDFs side by side; (2) yes, pages and the bear; (3) yes if the hook asks which side is C++;
  (4) weak, a small story only (the tool learns a new language); (5) yes, every claim is in `summary.txt`; (6) "My C++
  port now writes the same LEGO instructions." Strongest with real bricks of the bear as the payoff (ask the user).
- To record (user): open both PDFs in two viewer windows side by side (portrait, same zoom, Python left), flip the same
  pages (cover, parts list, 6 to 8 layer pages) with the keyboard, record with OBS or Win+G (1080 p, 30 fps, no cursor,
  no notifications); the timing takes as in R4 with new prefixes.
- Shot list draft (9:16, about 20 s): 0-2 s hook, two covers side by side, text "One is Python. One is my C++ port."
  (the labels stay hidden); 2-12 s page flip on both sides at once, one page per beat; 12-14 s reveal labels "Python" /
  "C++" with "64 pages, same text, same pictures"; 14-17 s the re-timed numbers from the PC (only those); 17-20 s the
  real bear in a hand if the user has it, else the cover. Say on screen: "letters drawn by another font engine".
- On-screen text idea: "One is Python. One is C++." / "64 pages. Same text."
- Caption draft (fill the PC numbers in):
  > Can you tell which one my C++ port made? I created a tool that turns a photo into LEGO build instructions (photo to
  > LEGO, custom LEGO MOC, a PDF building guide with every layer drawn and a parts list), and its brick step now runs in
  > C++ too. The bear's instructions from both: 64 pages, the same text on every page, the same pictures; only the
  > letters inside the pictures are drawn by another font engine. Python X s, C++ Y s on the same PC. Which model
  > should I build next?
  >
  > Built with DINOv3.
  > 3D shape from TRELLIS.2 (Microsoft, MIT licence).
  > Not affiliated with the LEGO Group. LEGO is a trademark of the LEGO Group.
  >
  > #lego #moc #legoinstructions
- Alt text: "Two LEGO instruction PDFs of a brick bear flipping page by page side by side, one made by Python and one
  by a C++ port, then the finished bear."

### 2027-01-02 R8 Porting my LEGO tool to C++: one month, same bricks on five platforms
- Step: Gate P10 | Commit: `main` `3a0c7a3` + the Gate P10 PR (branch `cpp/gate-p10`)
- What happened: the brick step of the tool now also runs in C++ on Windows, Linux, macOS, Android and iOS and gives
  the same pieces as Python on every test model. Gate P10 closed the port (Part A); Python removal (P11) comes next.
- Real numbers (read 2027-01-02 from the repo and one cloud run; re-read them if filming after more commits):
  - Time: first C++ commit 2026-12-03 (P0.1, #17), Gate P10 2027-01-02: 31 days.
  - Commits on `main` in that time: 82 (8 of them Dependabot bumps); PRs #17 to #115.
  - Tests: 1032 C++ tests (`ctest -N`, linux-gcc; 1032 of 1032 passed in the cloud), 58 Kotlin / Swift app tests,
    847 Python test functions (`def test_` in `tests/`, not counting parametrised cases).
  - Parity: 3002 metrics Python vs C++, 0 outside tolerance (`report.py --require`, cloud and the user's Mac);
    13 of 13 builds equal (pieces, CSV, pictures, PDF text; `compare_builds.py --itb`, user's Mac, P10.1).
  - Size: about 47 500 lines of C++ in `cpp/src`, `cpp/include`, `cpp/apps`, 24 900 in `cpp/tests`, 2 500 of
    Kotlin / Swift (`wc -l`, comments included).
  - From earlier entries: 16 777 216 colours with the same hash (R3); the bear's PDF, 64 pages with the same text
    (R5); the robot on a Nothing Phone (2) in 1.8 s, 392 pieces, 46 layers (P9.4).
- Raw material: the `ctest` and `report.py` lines of the Gate P10 review (STATUS.md); clips of R3, R5 and R6 once
  recorded.
- Idea check: (1) yes if the numbers sit on pictures, not on a terminal; (2) yes, the phone, the PDF, the bricks;
  (3) yes with the hook below; (4) yes, a month-long story (want: the tool on a phone; obstacle: make C++ give the
  very same bricks; end: it does); (5) yes, every number above is from real output; (6) "One month: my LEGO tool
  rewritten in C++, same bricks on five platforms." A plain counter reel ("tests and commits") would be weak (skill:
  text only); the counts are the repeated device, the phone and the real bear the payoff.
- To record (user): the R6 clip first (the bear built in the Android app, screen recording); a phone video of the real
  brick bear in a hand next to the phone showing the app's result; optional 3 s of the GitHub Actions page of `main`
  with the job list going green (portrait, zoomed, no user name). No terminal takes are needed.
- Shot list draft (9:16, about 30 s; cuts on the beat): 0-2 s the real bear in a hand, text "This bear's
  instructions came from my phone."; 2-4 s "31 days ago the tool only ran in Python."; 4-20 s one beat per clip with a
  counter pill in the same corner each time: CI page "5 platforms", R3 hash "16,777,216 colours, same answer", R5
  page flip "64 pages, same text", "1032 C++ tests", "82 commits", "3002 checks vs Python, 0 off"; 20-26 s the phone
  building (R6) "1.8 s on a phone" only if the R6 clip is the robot, else its own real time; 26-30 s the bear in a
  hand again, hold 3 s (loops to the first frame).
- On-screen text idea: "One month. Same bricks. Five platforms."
- Caption draft:
  > One month ago my LEGO tool only ran in Python. I created a tool that turns a photo into LEGO build instructions
  > (photo to LEGO, custom LEGO MOC, a PDF building guide with every layer drawn and a parts list), and in 31 days,
  > working with an AI coding assistant, its brick step was rewritten in C++: Windows, Linux, macOS, Android and iOS,
  > 1032 C++ tests, 3002 checks against Python, and the same bricks on every test model. Next the Python version
  > retires. What should the phone app do first?
  >
  > Built with DINOv3.
  > 3D shape from TRELLIS.2 (Microsoft, MIT licence).
  > Not affiliated with the LEGO Group. LEGO is a trademark of the LEGO Group.
  >
  > #lego #moc #legoinstructions
- Alt text: "A LEGO bear held next to a phone, then clips of a CI page, matching hashes, two instruction PDFs and a
  phone app building a LEGO model, with counters of tests and platforms."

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

### 2026-12-27 "Can I turn my dog into LEGO?" (Ein, the user's corgi)
- State: idea, on hold. The first test output is not good enough to film (user, 2026-12-27). Uses the Python tool, so it
  does not wait for the C++ port.
- Why: a dog reel of Ein (Christmas 2026, closed shops) got about 2.5k views against a usual 0.5k. That is one result, a
  hint and not proof. The idea is clear without sound and without knowing any code, and it has a character.
- Message: one photo of a real dog becomes a LEGO model, and she meets it. Ein is a she.
- Reel (9:16, about 20 s):

  | Time | Shot | On-screen text |
  |---|---|---|
  | 0-2 s | Hook: Ein looks into the camera | "Can I turn my dog into LEGO?" |
  | 2-5 s | Her photo goes into the tool | "One corgi. Zero LEGO skills." |
  | 5-9 s | Bricks appear layer by layer | the real piece count from the PDF |
  | 9-15 s | Fast cuts of building the model by hand | none |
  | 15-20 s | Payoff: Ein meets LEGO Ein (film her real first reaction, there is only one) | "She's not impressed." (change it to fit what she does) |

- Fallbacks: no bricks for it: end on the PDF cover next to the real Ein. Funny but bad output: "I asked my tool for a
  corgi. I got this.", then the better version as the payoff.
- Input pictures of the first test: `front.png`, `left.png`, `back.png`, `right.png` (512x512, transparent), cut out of
  holiday photos and videos, leash removed, fur colours matched. On the user's PC, outside the repo:
  `Desktop/Ein_swieta/Ein_lego_views/`.
- Likely causes of the bad output (not checked): the shape comes from the front picture only, and that one is turned to
  the side and hides the body length; her pose differs in all four pictures, so projected colours can land in the wrong
  place; the back picture is small and one paw is cut off.
- Next try: new photos in one session, Ein standing still in the same pose, camera at her height, plain background, no
  leash, front picture straight on. Compare all four pictures with the front picture alone, a new `--outdir` each run:
  `time python images_to_bricks.py --views <folder> --outdir out_ein_4views_2 -- --target-studs 14 --base 2`
- Ready to film when: people who know Ein recognise a corgi in the model (ears, white chest, short legs, tail) without
  being told.
- To record (user): the terminal during the good run; Ein looking into the camera for 3 s; the build by hand; the first
  meeting.
- Caption: follow the skill, with the model credits (this reel uses the picture-to-3D step).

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
- 2026-12-30 P7.5: the C++ instruction PDF puts every letter, line, box and picture where Python's reportlab puts it, to
  0.01 pt, on all pages of three builds (73, 157 and 64 pages). The one mismatch on the way: reportlab redraws a table
  that splits over two pages as single lines in another order; the port now copies that rule. Material for R5. No raw
  log (cloud comparison in the chat).
