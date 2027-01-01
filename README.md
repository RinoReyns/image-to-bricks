# image-to-bricks

Turn pictures of a character, or a coloured 3D model (GLB), into a LEGO build with step-by-step instructions.

Two steps, each usable on its own:

1. **Pictures -> 3D model** (`images_to_model.py`, NVIDIA GPU, Linux or WSL2): 1-4 pictures of a character (front, and
   optionally left, back, right) become a cleaned, coloured, watertight GLB. Shape from
   [TRELLIS.2-4B](https://github.com/microsoft/TRELLIS.2) (front picture), colours projected from all pictures. Every
   model comes with a licence package (`NOTICE.md`, `PROVENANCE.json`). Built with DINOv3.
2. **3D model -> bricks** (`model_to_bricks.py`, any computer): the GLB becomes the build and its instructions.

`images_to_bricks.py` runs both in one go.

The model is voxelised into plate-sized cells, its surface colours are matched to the LEGO palette, and the cells are
packed into real bricks and plates. Repair passes then tie loose or weakly attached parts to the rest. An optional stand
keeps the figure from tipping over. The output is a parts list, a top-down map per layer, 3D step views and an
instruction PDF. With your own brick inventory (`--stock`) it builds with the pieces you own and lists only the pieces still to buy.

## Example

The bear test figure (`tests/fixtures/public/bear.glb`), built 16 studs wide on a 2-plate stand with a pond:
1,033 pieces, 72 plate layers, one instruction page per layer.

| Input model | LEGO build |
|---|---|
| <img src="docs/images/bear_model.png" alt="Coloured 3D model of a bear" height="300"> | <img src="docs/images/bear_bricks.png" alt="The same bear built from bricks and plates" height="300"> |

A page of the instructions: the parts to place, a 3D view of the build so far, and the top-down map of the layer
(`2x3B` = a 2 x 3 brick, sizes without B are plates):

<img src="docs/images/bear_instructions_page.png" alt="Instruction page for layer 10" width="480">

The command:

```
python model_to_bricks.py tests/fixtures/public/bear.glb --rotate-x 90 --target-studs 16 --voxel-supersample 3 --hollow --shell 2 --colors "Nougat,Light Nougat,Dark Azure,Black,White" --trim-colors "Dark Azure" --trim-snap 12 --base 2 --base-shape rounded --base-color Green --base-zone "Dark Azure=pond:right:18" --front down --tie-recolor 10 --cleanup-small --fill-pinholes 3 --anchor-floating 2 --merge-plates --pdf --outdir lego_output_bear
```

## Install

One virtual environment, `.venv` in the project folder, runs everything. The brick step installs anywhere; the model
step needs an NVIDIA GPU and Linux, or WSL2 on Windows, and is added to the same `.venv` by a script.

### Brick step only (Windows, Linux, macOS)

Python 3.12 or newer.

```
python -m venv .venv
.venv\Scripts\activate          (Windows; on Linux / macOS: source .venv/bin/activate)
pip install -r requirements.txt
```

`requirements.txt` pins every package to the versions the regression tests were frozen with; other versions of numpy,
scipy or OpenCV can change the result slightly.

### Model step (pictures -> 3D model): Linux, or WSL2 on Windows

Needs an NVIDIA GPU with a driver >= 570 (checked on an RTX 5090), about 25 GB of disk, and once, by hand:

```bash
sudo apt install -y build-essential git curl libgl1 libglib2.0-0
curl -LsSf https://astral.sh/uv/install.sh | sh
# CUDA toolkit 12.8 (nvcc): https://developer.nvidia.com/cuda-12-8-0-download-archive
#   (on WSL2 choose "WSL-Ubuntu": the toolkit only, the driver is the Windows one)
sudo apt-get install -y cuda-toolkit-12-8   # when NVIDIA's apt repository is set up
```

The toolkit must be 12.8 even when a newer one (13.x) is installed: torch 2.7.1 and the three CUDA extensions are
built for 12.8. Toolkits live side by side; the setup finds `/usr/local/cuda-12.8` by itself (or set
`CUDA_HOME=/usr/local/cuda-12.8`) and stops with these steps when only another version is found.

TRELLIS.2 uses Meta's DINOv3 image encoder, which is gated on Hugging Face. Once per person: create an account
(https://huggingface.co/join), accept the licence on https://huggingface.co/facebook/dinov3-vitl16-pretrain-lvd1689m
(approval can take a while), create a "Read" token (https://huggingface.co/settings/tokens) and log in:
`uvx --from huggingface_hub hf auth login` (or `export HF_TOKEN=hf_...`). `uvx --from huggingface_hub hf auth whoami`
shows whether you are logged in. The login is only needed for the download; afterwards everything runs offline.

```bash
bash scripts/setup_images_to_model.sh            # adds the model step to .venv (creates it, Python 3.12, if missing)
bash scripts/reproduce_images_to_model.sh        # robot, frog, bear -> PASS/FAIL against the saved results (~5 min)
.venv/bin/python tests/test_images_to_bricks_gpu.py   # pictures -> model -> bricks, end to end (~3 min)
```

The setup checks the Hugging Face access first, then installs exactly what `lock/images_to_model/` lists (with
`--no-deps`, compared against the lock at the end): torch 2.7.1 + CUDA 12.8, TRELLIS.2, CuMesh and FlexGEMM at fixed
commits built for your GPU, and the model files at fixed revisions, each checked against its content hash (in
`.models/`, used offline). No NVIDIA research-only code (nvdiffrast, nvdiffrec) is installed, and a check confirms none
is loaded. `--fresh` rebuilds `.venv`; `VENV=.venv-images bash scripts/setup_images_to_model.sh` puts the model step
in an environment of its own.

**Windows:** the model step runs in WSL2. In PowerShell: `wsl --install -d Ubuntu-24.04`, then in Ubuntu clone the
repository into your Linux home folder (building on `/mnt/c` is very slow) and follow the Linux steps above. The brick
step also runs natively on Windows with its own `.venv`: make the GLB in WSL2 and build it on Windows
(`\\wsl$\Ubuntu-24.04\home\<you>\image-to-bricks\...`), or run `images_to_bricks.py` in WSL2 for both steps.

## Quick start

Build the robot test figure (12 studs wide, on a 2-plate stand) with a PDF:

```
python model_to_bricks.py tests/fixtures/public/robot.glb --rotate-x 90 --target-studs 12 --base 2 --pdf --outdir lego_output_robot
```

The output folder holds `robot_inventory.csv` (parts list), `robot_instructions.pdf`, the layer maps and step views in
`layers/`, flat front / back / left / right views, a stability report and `run_log.txt`. Use a new `--outdir` for
every run.

Useful options (all of them: `python model_to_bricks.py --help`):

| Option | What it does |
|---|---|
| `--target-studs N` | width of the build in studs |
| `--rotate-x / -y / -z DEG` | turn the model upright first (many GLB files are Y-up) |
| `--hollow --shell N` | hollow the inside, keep N studs of wall |
| `--colors "Red,Black,..."` | only these palette colours |
| `--base N` | stand of N plates under the figure (`--base-shape rounded`, `--base-color Green`, ...) |
| `--stock FILE.csv` | build from the pieces you own; writes a stock report and a buy list |
| `--pdf` | instruction PDF |
| `--front down` | mark where the figure's face looks on every layer map |

## Pictures to bricks in one command

```
python images_to_bricks.py --views tests/fixtures/public/characters/robot --outdir out_robot -- --target-studs 12 --base 2
```

`--views` is a folder with `front.png` and optionally `left.png`, `back.png`, `right.png`; or give the files one by one
with `--front` (required), `--left`, `--back`, `--right`. Pictures with a transparent background are used as they are;
on a plain background the character is cut out with u2net. Everything after `--` goes to `model_to_bricks.py`.
`--rotate-x 90` (the GLB is y-up), `--front` (found by the colour projection) and `--pdf` are set for you; the same
options after `--` win. Use a new `--outdir` every time:

- `out_robot/model/robot.glb`, `robot_package/` (`NOTICE.md`: what you may do with the model, required credits;
  `PROVENANCE.json`: every model and library with versions and licences) and `robot_work/` (cut-outs, meshes,
  `report.json`)
- `out_robot/bricks/`: the build, as with `model_to_bricks.py` (parts list, layer maps, `robot_instructions.pdf`)

`--shape-view NAME` (`front` by default, or `left`, `back`, `right`; also in `images_to_model.py`) picks the picture that
drives the TRELLIS.2 shape; every picture still colours the model. Use it when the front picture hides the outline: pick
the one that shows the whole body, e.g. a side view with all legs visible (one picture gives no width: expect a thin
model). See `docs/images_to_model/QUALITY_PLAN.md`.

`--shape-views front,NAME[,NAME...]` (2-4 pictures, front included; also in `images_to_model.py`; not with
`--shape-view`) gives TRELLIS.2 several pictures at once, so it sees the body from the front and the side and can build
real width. `--shape-views-mode concat` (default) joins their image features; `blend` runs the model once per picture
and mixes the result per voxel by which camera the voxel faces (about N times slower). Every picture still colours the
model. Without the option nothing changes.

`--shape-fit` (also in `images_to_model.py`; needs a picture besides front) fits one solid body to the outline of every
given picture after the clean step. When the TRELLIS.2 mesh is closed, it is filled, stretched to each side picture's
length and carved by every silhouette; a picture whose outline still matches below `--shape-fit-min-iou` (default 0.75)
is skipped with a WARNING. When the mesh is an open, torn shell, the body is built from the pictures' outlines (visual
hull, needs a left or right picture), rounded by the mesh seen from above. The pictures must show the same pose and be
cut out cleanly (no furniture in a cut-out). `report.json` gets `shape_fit` (source, match per picture) and
`shape_fit_min_iou`; `fitted.ply` is written to the work folder. Without the option nothing changes.

Ready-made models to try the brick step with: `models/` (e.g. `models/corgi/`, its README has the command and the
licence).

Put a `SOURCE.json` next to the pictures (`source`, `author`, `licence`, `notes`; see
`tests/fixtures/public/characters/robot/SOURCE.json`); without it the notice says the rights to the pictures are
unknown.

Each step on its own:

```
python images_to_model.py --views tests/fixtures/public/characters/robot --output out_model/robot.glb --height 0.3
python model_to_bricks.py out_model/robot.glb --rotate-x 90 --front down --target-studs 12 --pdf --outdir out_bricks
```

## Your own bricks (`--stock`)

The stock file is a CSV with one line per piece kind:

```
piece_type,width_studs,depth_studs,height_plates,color_name,quantity,shape
Plate,2,1,1,Red,20,
Brick,4,2,3,Black,6,
```

`tests/fixtures/public/stock.csv` is an example. `my_bricks_catalog/` has the scripts to keep such a catalogue
(`build_catalog.py`), edit it (`stock_editor.html`) and price the missing pieces of a build (`check_cost.py`, see
`check_cost.md`).

## Colouring a plain mesh

`tools/colorize_mesh.py` colours an untextured mesh from a few photos of the same object (plain background):

```
python tools/colorize_mesh.py model.glb photo1.png photo2.png photo3.png --outdir colorize_output --debug
```

It calibrates a camera per photo by silhouette matching and projects the photo colours onto the vertices. It needs
OpenGL (pyrender); see the script's help for the options.

## C++ version

The brick step is also written in C++20 (`cpp/`, library `itb`, command `itb`), for Windows, Linux, macOS, Android and
iOS. It takes the same options as `model_to_bricks.py` and gives the same pieces, CSV files and instruction content
(tests compare both, see `docs/cpp_port/ARCHITECTURE.md`). The model step (pictures -> GLB) stays Python.

**Build.** Needs CMake 3.28 or newer and a C++20 compiler (MSVC 2022, GCC 13, Clang 18, Xcode). From the project folder:

```
git submodule update --init --recursive
cd cpp
cmake --preset linux-gcc
cmake --build --preset linux-gcc
ctest --preset linux-gcc
```

Presets: `windows-msvc`, `linux-gcc`, `linux-clang`, `macos` (Debug builds: the same name with `-debug`), `android-arm64`,
`android-x86_64`, `ios-device`, `ios-simulator`. The build goes to `cpp/build/<preset>/`.

**Run the `itb` command.** The program is `cpp/build/<preset>/apps/itb/itb` (Windows: `cpp\build\windows-msvc\apps\itb\Release\itb.exe`).
Use a NEW `--outdir` for every run. The bear of the example above:

```
cpp/build/linux-gcc/apps/itb/itb tests/fixtures/public/bear.glb --rotate-x 90 --target-studs 16 --voxel-supersample 3 --hollow --shell 2 --colors "Nougat,Light Nougat,Dark Azure,Black,White" --trim-colors "Dark Azure" --trim-snap 12 --base 2 --base-shape rounded --base-color Green --base-zone "Dark Azure=pond:right:18" --front down --tie-recolor 10 --cleanup-small --fill-pinholes 3 --anchor-floating 2 --merge-plates --pdf --outdir lego_output_bear_cpp
```

`itb --help` lists every option.

**Run the tests.** `ctest --preset <preset>` runs the unit and parity tests. `python cpp/tools/parity/report.py cpp/build/<preset>`
writes `parity_report.md`, the table of all Python-versus-C++ metrics. `python cpp/tools/parity/compare_builds.py --itb
cpp/build/linux-gcc/apps/itb/itb --workdir parity_builds` builds every test case with Python and with `itb` and compares
the results; `cpp/tools/parity/benchmark.py` measures the speed.

**From Python.** The shared library `itb_capi` (target `itb_capi_shared`) has a plain C interface
(`cpp/include/itb/capi/itb_capi.h`); `cpp/tools/itb_capi.py` calls it with `ctypes`.

**Android and iOS test apps.** Both call the C interface; their tests check the robot's fingerprint.
- Android (Android Studio or the SDK, JDK 21, a phone with USB debugging or an emulator): from `cpp/platforms/android`,
  `gradlew.bat installDebug -Pitb.abis=arm64-v8a` (Linux and macOS: `./gradlew ...`). Open "Image to Bricks", choose
  Robot or a .glb, tap Build, then Open PDF. Tests on a running emulator: `gradlew connectedCheck -Pitb.abis=x86_64`;
  the C++ test programs on a device: `python cpp/tools/run_android_tests.py --preset android-x86_64`.
- iOS (a Mac with Xcode, CMake and `brew install xcodegen`): from the project folder,
  `python3 cpp/tools/build_ios_packages.py xcframework`, then `test-package` and `test-app` to run the tests on the
  simulator. To open the app: `cd cpp/platforms/ios/App`, `xcodegen generate`, open `ImageToBricksApp.xcodeproj`.
  The C++ test programs alone: `cmake -S cpp --preset ios-simulator`, `cmake --build cpp/build/ios-simulator --config Release`,
  `python3 cpp/tools/run_ios_simulator_tests.py`.

More: `docs/cpp_port/ARCHITECTURE.md` (modules, data flow, parity levels), `docs/cpp_port/DEVIATIONS.md`,
`docs/cpp_port/STATUS.md`.

## Tests

```
python tests/run_all.py
```

runs every test file (about 2 minutes). The golden builds in `tests/fixtures/public/` freeze the exact result of three
option-heavy builds, so any change in output shows up. The model step is tested without a GPU (fake shape model, real
clean-up, colour projection and licence package); `tests/test_images_to_bricks_gpu.py` runs it for real and is skipped
until the GPU setup is done. See `tests/README.txt`.

Development checks (`pip install -r requirements-dev.txt`): `pre-commit run --all-files` runs ruff, mypy, vulture and
basic file checks; CI runs the same plus the tests on Linux and Windows (Python 3.12 and 3.13).

## License

GPL-3.0-or-later, see `LICENSE`. The model step uses third-party models and libraries under their own licences, see
`THIRD_PARTY_NOTICES.md`; models made with it must show the credit "Built with DINOv3".
