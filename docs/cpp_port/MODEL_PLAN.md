# Pictures -> 3D model in C++: execution plan (Part B of the C++ port)

Written 2026-12-03. Read `docs/cpp_port/PLAN.md` sections 2 (rules), 5 (clean code in C++) and 9 (why the model is not
ported as is) first: they apply here unchanged. This plan is deliberately slow: every layer is rewritten, checked
against the original, and only then built on. Keep the Status table up to date, one line per step. Same branch and PR
rules as PLAN.md 2.2: one small PR per step, pushed by the user, merged to `main` when CI is green.
**The model rule of PLAN.md 2.6 is a hard requirement here too** (Opus: M0-M2, M4-M7, M9; Sonnet: M3, M8).

## Status

| Step | State | Commit | Model | Notes |
|---|---|---|---|---|
| M0.1 | not started | | Opus | starts after Gate P1 of PLAN.md |
| M0.4 | not started | | Opus | Hexagon probe, user runs it on the phones |

> Note: steps 3b (several pictures into TRELLIS.2) and 5 (silhouette fit per picture) of
> `docs/images_to_model/QUALITY_PLAN.md` may change the Part B input from one picture to several. Read that plan
> before M0 and re-check the model inputs at M1.
> 3b is in (`--shape-views`, opt-in; the default path is still the front picture alone). If the Ein check makes it the
> default, Part B needs several image encoder passes per run, plus either joined tokens (`concat`) or one flow pass
> per picture and per-voxel weights in both samplers (`blend`); the stages are those of `run()` for `1024_cascade`
> without the texture latent.

## 1. Goal

Our own C++ implementation of **exactly the model step we use today** (engine `trellis-proj`): background removal ->
TRELLIS.2-4B shape (front picture) -> mesh -> our clean step -> colours projected from all pictures -> GLB + licence
package. Same weights (copied from the original files), same maths, no training code, no options we do not use.
It runs on Windows, Linux, macOS, Android and iOS, on each device's own hardware: CPU everywhere, CUDA on NVIDIA,
Metal on Apple, Vulkan / OpenCL on Android GPUs, and later NPUs where it pays off.

**Engine: ggml** (MIT, C/C++, CMake). One graph API with CPU, CUDA, Metal, Vulkan, OpenCL (Adreno-optimised) and
Hexagon backends, built-in weight quantisation (q8_0, q4_K, ...). We write the model in C++ on top of it; ops ggml lacks
(sparse 3D convolution) are composed from ggml ops first and become custom kernels per backend only when the profile
says so. Check the ggml version and its op-support table per backend at M0.2.

**Reference = the existing Python step** (`image_to_bricks/images_to_model/`, pinned in `lock/images_to_model/`).
It is never changed for this work.

## 2. Ground rules specific to the model

- **Fixed configuration only:** our resolution, our sampler and step counts, our seeds, shape only (no texture
  stage: colours come from projection). Anything the original supports but we do not use is not ported.
- **Same noise:** the flow samplers start from random noise. The C++ code never tries to reproduce PyTorch's RNG.
  The recorder (M1) saves the initial noise tensors, the tests feed them in, and the product uses our own seeded
  generator (written once, used by the clean reference and the C++ code alike).
- **Big fixtures stay private:** real activations are hundreds of MB. They live in `private/model_reference/`
  (git-ignored), made on the user's Linux GPU machine. Only summaries (shapes, sha256, statistics) are committed.
- **CI uses a tiny model:** the clean reference (M2) can build the same architecture with small widths and random
  weights; its fixtures are small and committed, so every CI platform tests every layer type. Real weights are only
  used on the Linux GPU machine and on the test phones.
- **Licences first:** TRELLIS.2 code + weights MIT, u2net weights Apache-2.0, DINOv3 under its own licence ("Built
  with DINOv3"). Before any weights go into an app or a download: confirm in M0.3 that the DINOv3 licence allows
  shipping them; if unclear, stop and ask. Nothing from nvdiffrast, nvdiffrec, cubvh or RMBG-2.0, ever.
- Clean-code rules of `PLAN.md` section 5 apply to the C++ code and to every new Python file (strict ruff + mypy).

### 2.1 Android emulator vs real phone
| Part | Android emulator (CI and PC) | Real phone |
|---|---|---|
| CPU backend, whole chain | yes: x86_64 image in CI; arm64 image on an ARM host (Apple Silicon Mac) | yes |
| Vulkan backend | yes, for correctness only: host GPU on the PC, SwiftShader (software) in CI; its speed means nothing | yes |
| Adreno OpenCL, Hexagon NPU | no (Snapdragon only) | Nothing Phone (3) / (2) |
| Speed, heat, battery | no | only here |

- CI (from M3 on): the emulator runs the CPU and Vulkan tests with the tiny model on every PR.
- Memory check: one emulator set up like a small phone (8 GB RAM like the Phone (2), the app's heap limit, the same
  Android version) runs the real-size memory plan of each stage, to catch out-of-memory crashes before M8.
- The real phones are only for what the emulator cannot show: speed, heat, OpenCL, Hexagon, real weights.

### 2.2 Prior art: TRELLIS.2 on Apple MLX (noted 2026-12-31, user)
Others have already run TRELLIS.2 without CUDA or PyTorch, so the model step can run on other hardware. It is worth
reading at M0 (inventory), M6.2 (Metal) and M7 (precision). The facts come from the project pages, as read on 2026-12-31.
- [`appautomaton/mlx-spatial`](https://github.com/appautomaton/mlx-spatial) (code MIT;
  [TRELLIS.2 guide](https://github.com/appautomaton/mlx-spatial/blob/main/docs/trellis2.md)) with the 8-bit weights
  [`appautomaton/trellis2-mlx-8bit`](https://huggingface.co/appautomaton/trellis2-mlx-8bit). Affine 8-bit, group size
  64, **only the large matrices** (attention QKV / output, cross-attention, DiT / ConvNeXt MLP, DINOv3, RMBG). **All
  dense and sparse convolutions**, norms, embeddings, biases and the input / output layers stay BF16 / FP16 / FP32. The
  bundle is 11.2 GB instead of 18.5 GB. One 512-resolution run with 12 steps took 152 s with a 3.5 GB peak (one run,
  not a benchmark). This matches the plan of M7: quantise the matrices and keep the first / last layers and norms higher.
- [`lyonsno/trellis2mlx`](https://github.com/lyonsno/trellis2mlx) (code MIT): the whole chain in MLX (DINOv3,
  sparse structure, shape flow, optional cascade, mesh extraction and clean-up, texture, UV, GLB). Its numbers:
  M2 Pro 16 GB, textured shoe with cascade 21 min, 6.75 GB peak RSS. 4-bit cut the flow weights about 6.4x but was
  not faster.
- What it does not answer for us: how sparse convolution is done (neither page says), and nothing runs on a phone
  (both need a Mac with 16 GB or more). Licences: the RMBG-2.0 weights in the 8-bit bundle are CC BY-NC 4.0
  (non-commercial). We use u2net (Apache-2.0) for the background, so we take ideas and the quantisation scheme from
  these projects, not their weights. DINOv3 keeps its own licence (section 2).

## 3. Metrics and tolerances

**Noise floor first (M1.3).** Before setting any threshold, measure how much the original differs from itself: two
runs on the GPU with the same seed, and GPU vs CPU in fp32. No C++ threshold may be stricter than what the original
itself can hold, nor looser than the table below without the user's yes.

| Level | Compared | Metric | Tolerance |
|---|---|---|---|
| Op (M3) | one ggml op / composed op vs PyTorch, fp32, CPU | max relative error; cosine | <= 1e-5; >= 0.999999 |
| Module, clean reference (M2) | our PyTorch module vs the original module, fp32 | cosine; max abs error / max abs reference | >= 0.99999; <= 1e-4 |
| Module, C++ CPU fp32 (M4) | C++ module vs clean reference, same inputs | cosine; max abs / max abs reference | >= 0.9999; <= 1e-3 |
| Sampler stage | final latent of each flow stage from the same noise | cosine | >= 0.999 |
| Sparse structure | occupied voxels after the threshold | IoU vs reference | >= 0.99 |
| Mesh vs original step | our GLB vs the Python step's GLB, same pictures | F-score@2 %; Chamfer (height units); volume IoU | >= 0.98; <= 0.005; >= 0.97 |
| Mesh vs true shape | robot / frog / bear true shapes | must-pass criteria of `private/project_docs/trellis2-decision-criteria.md` | all pass (6/6 watertight, F@2 % >= 0.85, Chamfer <= 0.015, outline IoU >= 0.90 / 0.80) |
| LEGO grid | voxel grid at the brick step's size vs from the original GLB | IoU | >= 0.97 |
| Bricks | full brick build vs from the original GLB | piece count difference; visible-colour agreement | <= 3 %; >= 97 % |
| GPU backend (M6) | each module on CUDA / Metal / Vulkan / OpenCL vs C++ CPU fp32 | cosine | >= 0.999; end-to-end rows above still pass |
| Precision (M7) | fp16 / q8_0 / q4 module vs fp32 | cosine per module | fp16 >= 0.999; q8 >= 0.995; q4 >= 0.98; end-to-end rows above still pass, else the module keeps the higher precision |
| Determinism | same input, same device, same backend, twice | bytes of the GLB | identical |
| Speed, memory (M8) | pictures -> GLB on the test phones | seconds; peak memory | Nothing Phone (3): <= 3 min (first target), <= 60 s (stretch); <= 3 GB; no thermal shutdown. Nothing Phone (2): report |

Every comparison is a test that prints its numbers; `cpp/tools/model_reference/report.py` collects them into one
table per run for the gate messages.

## 4. Where the code lives

```
cpp/tools/model_reference/     Python (strict rules): recorder, clean reference model, fixture writer, report
cpp/src/model_step/
  tensor_io/       safetensors reader, name map (original weight names -> our modules), fixture reader
  engine/          ggml context, backend choice (CPU / CUDA / Metal / Vulkan / OpenCL), memory plan per stage
  layers/          linear, norms, activations, attention, conv2d, conv3d, sparse_conv, positional encodings
  background/      u2net background removal + crop / pad as the Python step does
  dinov3/          image encoder
  flow/            flow transformer blocks, conditioning, the sampler
  structure/       sparse structure decoder (dense)
  shape/           structured-latent flow stages, shape decoder (sparse)
  mesh/            mesh extraction + hole filling (our code, replaces o_voxel / CuMesh), our clean step
  colours/         projection from the pictures
  output/          GLB writer, licence package (PROVENANCE.json, NOTICE.md), same content as Python
cpp/tests/model_step/          unit tests (tiny model), parity tests (private fixtures, skipped when missing)
docs/cpp_port/model/           INVENTORY.md, NOISE_FLOOR.md, DECISIONS.md
```

## 5. Steps

Estimates are agent working days with the user running the GPU and phone parts. Development is on the user's Windows PC;
GitHub CI covers Linux, and the Linux GPU machine runs all GPU work (PLAN.md 2.3). Total for M0-M8 about
**3-4 months**; M9 is optional. One commit and one PR per step.

### M0 Read and inventory, no code (3 days)
- **M0.1** Read the TRELLIS.2 source at the pinned commit (`lock/images_to_model/`) and our
  `trellis_engine.py` / `pipeline.json` settings. Write `docs/cpp_port/model/INVENTORY.md`: every module we run, in
  order, with input / output shapes for the robot case, parameter count, dtype, the weight file and tensor names it
  reads, and every operation it uses (one line each). Mark what is dense, what is sparse, and what we skip (texture
  stage, training code, other backends).
- **M0.2** Op coverage: for every operation in the inventory, does ggml have it on CPU / CUDA / Metal / Vulkan /
  OpenCL? Which ones must be composed (sparse conv = gather -> matrix multiply -> scatter-add) or written as custom
  kernels? Estimate the share of compute per module (FLOPs at our resolution). Write it into INVENTORY.md.
- **M0.3** Licences of every weight file and every library; can each be shipped in an app or as a download? Stop and
  ask on anything unclear (DINOv3 first).
- **M0.4** Hexagon NPU probe on the user's phones (the user runs it; the agent writes the exact commands). Build
  ggml / llama.cpp with its Snapdragon toolchain Docker image and the `arm64-android-snapdragon-release` preset
  (needs the Hexagon SDK from Qualcomm, free after accepting its licence), push the package with `adb`, then run
  `test-backend-ops` on the Hexagon device (`HTP0`). Record in `docs/cpp_port/model/DECISIONS.md` for the Nothing
  Phone (3) and the Phone (2): is `HTP0` listed, which `libggml-htp-v*` library loads (Hexagon version), does the
  session start or fail on an unsigned process domain (`createUnsignedPD`), and which ops pass. Expected: the
  Phone (3) works if its Hexagon version is v73-v81; the Phone (2) (Snapdragon 8+ Gen 1) is likely not supported.
  No code of ours yet, this is only a check of the phones. Result decides whether M9 can use the Hexagon NPU.
- **Gate M0:** the user reads INVENTORY.md and agrees on the scope and the order of modules.

### M1 Reference recorder (3 days, Linux GPU machine)
- **M1.1** `recorder.py`: forward hooks on every module of the original pipeline; saves inputs, outputs and the
  initial noise of every sampler stage for robot / frog / bear into `private/model_reference/<case>/`, plus a
  committed `summary.json` (shapes, dtypes, sha256, min / max / mean / std).
- **M1.2** The same recorder on the tiny random-weight model (needs M2.1's builder; do M1.2 after M2.1): small
  fixtures, committed under `cpp/tests/model_step/fixtures/`.
- **M1.3** Noise floor: run the original twice on the GPU and once on the CPU in fp32; write the per-module cosine
  and the mesh metrics into `NOISE_FLOOR.md`.
- **Gate M1:** fixtures for three cases, noise floor written, the tolerances of section 3 confirmed or adjusted with
  the user.

### M2 Clean reference in PyTorch (1.5-2 weeks)
The readable spec the C++ code follows: our own PyTorch modules, standard ops only (`scaled_dot_product_attention`,
sparse convolution as gather / matmul / scatter-add, no xformers, FlexGEMM, Triton, CuMesh or o_voxel), loading the
original weights through the name map.
- **M2.1** Layers + model builder (real and tiny sizes), weight loading with a check that every tensor is used once.
- **M2.2** One module at a time in data-flow order (background removal, preprocessing, DINOv3, structure flow +
  sampler, structure decoder, shape flow stages, shape decoder), each checked against the M1 fixtures (section 3,
  "clean reference" row).
- **M2.3** Mesh extraction and hole filling as our own code (replacing o_voxel / CuMesh), then the existing clean
  step and projection; end-to-end mesh metrics vs the original step.
- **Gate M2:** the clean reference passes every row of section 3 up to "LEGO grid" on all three cases, on CPU in
  fp32. **Reel R11** ("I rewrote a 4-billion-parameter 3D model and it matches").

### M3 C++ engine foundation (1 week)
- **M3.1** ggml as a submodule (pinned tag), added as SYSTEM in `ItbThirdParty.cmake`, CPU backend on all presets.
- **M3.2** `tensor_io`: safetensors reader (memory-mapped), name map, fixture reader.
- **M3.3** `layers/`, one op test each against the tiny fixtures (section 3, "Op" row); the composed sparse
  convolution gets the most tests (empty sets, single voxel, borders, different kernel offsets).
- **Gate M3:** every layer type passes on all five platforms' CPU (CI with the tiny model).

### M4 C++ modules on CPU, fp32 (3-4 weeks)
Same order as M2.2 / M2.3, one step per module, each against the clean reference fixtures (tiny in CI, real on the Linux
GPU machine): background, preprocessing, DINOv3, flow blocks + sampler, structure decoder, shape stages, shape decoder,
mesh, clean, projection, GLB + licence package. Plus the C API `itb_model_from_pictures(...)`.
- **Gate M4 (= M5 below, on the Linux GPU machine).**

### M5 End to end on the desktop CPU (2-3 days)
- `itb model --views DIR --output X.glb` (same options as `images_to_model.py` that we use), then the brick step.
- All rows of section 3 up to "Bricks" pass for robot / frog / bear; time and memory recorded (expect it to be slow).
- **Gate M5:** user's yes after a Blender side-by-side (original vs C++ GLB). **Reel R12** ("my C++ version on a
  plain CPU, real timer").

### M6 GPU backends (3-5 weeks)
In this order, each with the "GPU backend" row of section 3 and the end-to-end rows:
- **M6.1** CUDA (Windows / Linux, the user's NVIDIA card): also the speed comparison with the Python step.
- **M6.2** Metal (macOS, then iOS on the simulator for correctness only).
- **M6.3** Vulkan (Android; also run on the desktop to compare with CUDA). Correctness on the emulator in CI
  (SwiftShader, tiny model, section 2.1); speed only on the Phone (3).
- **M6.4** OpenCL with the Adreno kernels (Snapdragon phones), only if Vulkan is slow on the Phone (3).
- Ops a backend lacks: profile first; write a custom kernel only for the ones that take real time, one per step,
  each with its own parity test.
- **Gate M6:** every backend passes on its platform; profile table per backend in `DECISIONS.md`.

### M7 Precision ladder (1-2 weeks)
- Per module: fp16, then q8_0, then q4 (ggml types) for the weights; norms, embeddings and the first / last layers
  stay higher unless the numbers allow otherwise. Record every module's chosen precision and its numbers in
  `DECISIONS.md`.
- **Gate M7:** end-to-end rows of section 3 pass at the chosen precisions; weight size and peak memory recorded.

### M8 Phones (2 weeks)
- **M8.1** Android test app (from PLAN.md P9.2) gets "pictures -> model -> bricks": the Nothing Phone (3) first, then
  the Phone (2). Weights download on first use with sha256 check; stages loaded one at a time; progress shown.
- **M8.2** iOS (Metal) through the iOS test app, in the simulator for correctness only: no real iOS device (PLAN.md
  section 1).
- **M8.3** Speed, memory and heat: 3 runs per device, numbers into `DECISIONS.md`. Before the first real-phone run,
  the memory-limited emulator of section 2.1 must pass with the real-size memory plan.
- **Gate M8:** the "Speed, memory" row passes on the Phone (3), or the user decides what is acceptable. **Reel R13**
  ("pictures to LEGO instructions on my phone, no server").

### M9 NPU (optional, 2-4 weeks)
Only if M8 misses its target and M0.4 showed a working `HTP0` session: move the heaviest dense blocks (DINOv3, flow
transformer blocks) to the Hexagon NPU (ggml's Hexagon backend) or Core ML / the Neural Engine on iOS (only with a real
device, which is out of scope: PLAN.md section 1), with the same parity rows. User decision after M8.
Known limits (check again at M9): ggml's Hexagon backend is experimental and mainly covers transformer operations
(matrix multiply, add, normalisation, RoPE, softmax), so the sparse 3D layers stay on the GPU; one NPU session maps
only about 3.5 GB, so bigger weights are split over several sessions (ggml's multi-device split); some phones refuse
unsigned process domains (M0.4 tells whether ours do).

## 6. When to stop and ask (in addition to PLAN.md 2.4)
- A module misses its tolerance after 2 days of looking: write what was found to `DECISIONS.md`, then ask.
- A backend lacks an op that takes more than 10 % of the time and there is no composed version.
- The noise floor (M1.3) is larger than a tolerance in section 3.
- Any licence question; any wish to use a different model or different weights.

## 7. Reel moments (log them in `docs/cpp_port/REEL_LOG.md`)
| Id | After | Idea |
|---|---|---|
| R11 | Gate M2 | "I rewrote a 4-billion-parameter 3D model, and it matches the original" (cosine numbers on screen) |
| R12 | Gate M5 | "The same model in my own C++, on a plain CPU" (real timer, even if slow) |
| R13 | Gate M8 | "Pictures to LEGO instructions on my phone, no server" (phone screen recording, flight mode) |
| R14 | M6 / M7 | "From fp32 to 4 bits: what the model loses" (side-by-side meshes, real numbers) |
