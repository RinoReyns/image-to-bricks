# corgi.glb

Generated 2026-12-27T18:21:02+00:00 by image-to-bricks (images_to_model), engine `trellis-proj`.

## What you may do with this model

**permissive-with-attribution** — Permissive licences only. Keep NOTICE.md with the model and show the required credits.

Required credit wherever the model or images of it are shown:

- Built with DINOv3

Conditions:

- dinov3: Show "Built with DINOv3" wherever results are shown; follow the acceptable use policy.

## Input pictures

- source: photos taken by the project owner of his own dog
- author: RinoReyns (project owner)
- licence: CC BY-NC 4.0
- notes: Own photos; the model may be shared under CC BY-NC 4.0 with the credits in NOTICE.md.
- front.png sha256 c62274e0835798d99e154be8986388276db0cac80a063fb33d31fd652ac22130
- left.png sha256 a8a932068ef7988bf4e6b5908261f69dc08f27c1544709911ba3e833ce0ea597
- right.png sha256 c213eb76ebad15de43611a05de64f0b89dad97421c6cd02bbbd806869508c24b

## Models and libraries used

| Component | Role | Licence | Version / revision | Link |
|---|---|---|---|---|
| image-to-bricks | pipeline (cut-out, clean, colour projection, place, packaging) | GPL-3.0-or-later | git b4f7ef4ef65d | https://github.com/RinoReyns/image-to-bricks |
| rembg | background removal library | MIT | 2.0.87 | https://github.com/danielgatis/rembg |
| u2net | background removal weights (u2net.onnx) | Apache-2.0 | sha256 8d10d2f3bb75ae3b | https://github.com/xuebinqin/U-2-Net |
| onnxruntime | runs the u2net weights | MIT | 1.32.0 | https://github.com/microsoft/onnxruntime |
| trimesh | mesh I/O | MIT | 5.2.2 | https://github.com/mikedh/trimesh |
| fast-simplification | mesh reduction | MIT | 0.2.0 | https://github.com/pyvista/fast-simplification |
| numpy | arrays | BSD-3-Clause | 2.2.6 | https://github.com/numpy/numpy |
| scipy | distance fields, filters | BSD-3-Clause | 1.18.1 | https://github.com/scipy/scipy |
| scikit-image | marching cubes, image regions | BSD-3-Clause | 0.26.0 | https://github.com/scikit-image/scikit-image |
| pillow | image I/O | MIT-CMU (HPND) | 12.3.0 | https://github.com/python-pillow/Pillow |
| pytorch | GPU runtime | BSD-3-Clause | 2.7.1+cu128 | https://github.com/pytorch/pytorch |
| trellis2 | shape model (microsoft/TRELLIS.2-4B) + trellis2 code + O-Voxel | MIT | hf revision af44b45f2e35, git 75fbf0183001 | https://github.com/microsoft/TRELLIS.2 |
| trellis-image-large | sparse-structure decoder used by TRELLIS.2 (microsoft/TRELLIS-image-large) | MIT | hf revision 25e0d31ffbeb | https://huggingface.co/microsoft/TRELLIS-image-large |
| dinov3 | image encoder inside TRELLIS.2 (facebook/dinov3-vitl16-pretrain-lvd1689m) | DINOv3 License (Meta, custom, worldwide) | hf revision ea8dc2863c51 | https://ai.meta.com/resources/models-and-libraries/dinov3-license |
| cumesh | mesh hole filling (CuMesh core, without its cubvh part) | MIT | 0.0.1 | https://github.com/JeffreyXiang/CuMesh |
| flexgemm | sparse convolution kernels | MIT | 1.0.0 | https://github.com/JeffreyXiang/FlexGEMM |
| xformers | attention kernels | BSD-3-Clause | 0.0.31.post1 | https://github.com/facebookresearch/xformers |
| utils3d | 3D utilities | MIT | 0.0.2 | https://github.com/EasternJournalist/utils3d |
| projection-colours | colours projected from the input pictures (image-to-bricks, numpy) | GPL-3.0-or-later |  | https://github.com/RinoReyns/image-to-bricks |

Restricted (NVIDIA research-only) modules loaded during the run: none.

This notice records licences as read from each project; it is not legal advice.
