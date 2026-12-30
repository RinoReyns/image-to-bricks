# Third-party components of the model step (images_to_model, engine trellis-proj)

Everything scripts/setup_images_to_model.sh installs or downloads and the model step runs, with its licence (the
brick step's packages are in requirements.txt). Read from each project's licence
(2026-11-21); this is a record, not legal advice. Every generated model also gets its own NOTICE.md and
PROVENANCE.json with the exact versions used.

**Required credit wherever models made with this project (or images of them) are shown: "Built with DINOv3".**

| Component | Role | Licence | Link |
|---|---|---|---|
| rembg | background removal library | MIT | https://github.com/danielgatis/rembg |
| u2net | background removal weights (u2net.onnx) | Apache-2.0 | https://github.com/xuebinqin/U-2-Net |
| onnxruntime | runs the u2net weights | MIT | https://github.com/microsoft/onnxruntime |
| trimesh | mesh I/O | MIT | https://github.com/mikedh/trimesh |
| fast-simplification | mesh reduction | MIT | https://github.com/pyvista/fast-simplification |
| numpy | arrays | BSD-3-Clause | https://github.com/numpy/numpy |
| scipy | distance fields, filters | BSD-3-Clause | https://github.com/scipy/scipy |
| scikit-image | marching cubes, image regions | BSD-3-Clause | https://github.com/scikit-image/scikit-image |
| pillow | image I/O | MIT-CMU (HPND) | https://github.com/python-pillow/Pillow |
| pytorch | GPU runtime | BSD-3-Clause | https://github.com/pytorch/pytorch |
| trellis2 | shape model (microsoft/TRELLIS.2-4B) + trellis2 code + O-Voxel | MIT | https://github.com/microsoft/TRELLIS.2 |
| trellis-image-large | sparse-structure decoder used by TRELLIS.2 (microsoft/TRELLIS-image-large) | MIT | https://huggingface.co/microsoft/TRELLIS-image-large |
| dinov3 | image encoder inside TRELLIS.2 (facebook/dinov3-vitl16-pretrain-lvd1689m) | DINOv3 License (Meta, custom, worldwide) | https://ai.meta.com/resources/models-and-libraries/dinov3-license |
| cumesh | mesh hole filling (CuMesh core, without its cubvh part) | MIT | https://github.com/JeffreyXiang/CuMesh |
| flexgemm | sparse convolution kernels | MIT | https://github.com/JeffreyXiang/FlexGEMM |
| xformers | attention kernels | BSD-3-Clause | https://github.com/facebookresearch/xformers |
| utils3d | 3D utilities | MIT | https://github.com/EasternJournalist/utils3d |

Conditions:

- dinov3: Show "Built with DINOv3" wherever results are shown; follow the acceptable use policy.

Also installed: the remaining Python packages in `lock/images_to_model/requirements-gpu.txt` (dependencies of the above;
permissive licences: MIT, BSD, Apache-2.0, PSF, MPL-2.0 for certifi), and NVIDIA CUDA runtime libraries
(`nvidia-*` wheels, NVIDIA CUDA EULA, redistributable runtime parts).

Not installed and not used: nvdiffrast, nvdiffrec (NVIDIA Source Code License, research/evaluation only);
briaai/RMBG-2.0 (CC BY-NC, replaced by the project's u2net cut-out). CuMesh ships cubvh code that contains NVIDIA
instant-ngp parts; it is built but never loaded (checked at every run and recorded in each NOTICE.md).

# Third-party components of the C++ port (`cpp/`)

| Component | Role | Licence | Link |
|---|---|---|---|
| googletest v1.18.0 | unit tests only (git submodule, not shipped) | BSD-3-Clause | https://github.com/google/googletest |
| nlohmann/json v3.12.0, Copyright (c) 2013-2025 Niels Lohmann; its header includes parts under their own notices | reads the parity fixtures in the tests (git submodule, not shipped yet) | MIT | https://github.com/nlohmann/json |
| cgltf v1.15, Copyright (c) 2018-2021 Johannes Kuhlmann | reads GLB / glTF files (git submodule, compiled in) | MIT | https://github.com/jkuhlmann/cgltf |
| jsmn (inside cgltf), Copyright (c) 2010 Serge A. Zaitsev | JSON parser of cgltf | MIT | https://github.com/zserge/jsmn |
| picosha2 v1.0.1, Copyright (C) 2017 okdshin | sha256 of the full colour tables in the parity tests (git submodule, header only, not shipped yet) | MIT | https://github.com/okdshin/PicoSHA2 |
| OpenCV 5.1.0, ported (not linked): `color_lab.cpp` (RGB2Lab_f, Lab2RGBfloat, RGB2Lab_b, splineBuild, the Lab tables; its RGB->Lab conversion is based on RGB2Lab.m by Mark Ruzon from C code by Yossi Rubner) and the `cbrt` / `exp` / `log` / `pow` of `softfloat.cpp` with their tables | `cpp/src/numeric/colour/` (compiled in) | Apache-2.0 | https://github.com/opencv/opencv |
| libharu v2.4.6, Copyright (C) 1999-2006 Takeshi Kanno, Copyright (C) 2007-2009 Antony Dovgal | writes the instruction PDF (git submodule, compiled in) | zlib | https://github.com/libharu/libharu |
| zlib v1.4, Copyright (C) 1995-2026 Jean-loup Gailly and Mark Adler | compression of the instruction PDF (git submodule, compiled in) | zlib | https://github.com/madler/zlib |
| DejaVu Sans 2.37 (`assets/fonts/DejaVuSans.ttf`), Copyright (c) 2003 Bitstream, Inc. (Bitstream Vera; DejaVu changes public domain) | the letters of every picture, in Python and C++; the PDF cover credits it; licence text in `assets/fonts/DejaVuSans.LICENSE.txt` | Bitstream Vera licence | https://dejavu-fonts.github.io/ |
