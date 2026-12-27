# images_to_model: quality plan

The model step (`images_to_model.py`, engine `trellis-proj`) turns 1-4 pictures of a character into a GLB. Today the
shape comes from the **front picture alone** (TRELLIS.2 takes one picture) and every picture only **colours** the
mesh. When the front picture is a poor view of the outline (for example seen from above, with the legs hidden), the
mesh misses those parts, and nothing in the run says how well the mesh fits the other pictures. This plan lists the
steps that improve the shape, one small commit each.

## Rules

- **Backward compatible: existing commands give identical output.** Without a new option the code path is exactly
  the old one: same `report.json` (timings aside), same meshes, same GLB, same log lines. `report.json` and
  `PROVENANCE.json` only gain keys, and only when a new option is used; no key is renamed, dropped or changed in
  meaning. No existing option is renamed, removed or given a new default. Every step has a test that pins the default
  output.
- Python-side changes only. The golden builds (`python tests/test_golden_builds.py local`) and
  `python cpp/tools/parity/make_stage_fixtures.py --check` stay unchanged after every step.
- Ported brick-step code (`mesh/`, `colours/`, `packing/`, `base/`, `analysis/`) is not touched without the user's yes
  first and a C++ copy of the change (as P4.3c did).
- The model rule of `docs/cpp_port/PLAN.md` 2.6 applies: each step has one required model. Before any other action,
  compare your own model with the table; if it is not the required one, stop, change nothing and answer: "Step <id>
  needs <model>; this conversation runs <your model>. Start a new conversation with <model>." Only the user can
  override this in the chat, for one step; record the override in the Notes.
- One commit per step (branch `images-to-model/<step>-<topic>`), tests green first, no attribution line in the commit
  message, and the answer names the next step and its model.
- Every new option is documented in the README and in `--help`, validated at the command line, and tested with
  synthetic data.

## Status

| Step | What | Model | State | Notes |
|---|---|---|---|---|
| 3a | `--shape-view`: choose the photo that drives the TRELLIS shape | Sonnet | done | branch `images-to-model/3a-shape-view`; see below |
| 3b | `--shape-views` / `--shape-views-mode concat\|blend`: several photos drive the TRELLIS.2 shape together; adopt as default only if fit and bricks improve; affects Part B | Opus | done, opt-in, not adopted: both modes give an open, torn shell; re-check blend after 4a | branch `images-to-model/3b-multi-view-shape`; one commit over the ~400-line limit, accepted by the user 2026-12-27; see below |
| 4a | `--shape-fit` / `--shape-fit-min-iou`: one solid body that matches every given photo's outline: the TRELLIS mesh made solid, then carved and stretched by the photos' silhouettes (known cameras); a torn shell becomes the visual hull; no change in `mesh/voxelize.py` (ported code) | Opus | done, opt-in; GPU run 2026-12-27: works as designed, no gain on the best photo set (sides skipped) | branch `images-to-model/4a-shape-fit`; one commit over the ~400-line limit, accepted by the user 2026-12-27 (no split); see below |
| 5 | silhouette fit per photo in `report.json` and the log, warning below 0.75 | Sonnet | not started | |

Next step after 4a: **5 (Sonnet)**.

## 3a: `--shape-view`

```
python images_to_bricks.py --views DIR --shape-view right --outdir OUT -- --target-studs 18
python images_to_model.py  --views DIR --shape-view right --output model.glb --height 0.3
```

`--shape-view NAME` (`front`, `left`, `back` or `right`; the picture must be given) hands the cut-out of that photo to
TRELLIS.2. All given photos still go to the colour projection. Use it when the front photo does not show the whole
outline: pick the one that does, for example a side view with all legs visible. One photo gives TRELLIS no width, so a
mesh made from a side view alone can be thin.

How the orientation is kept: TRELLIS.2 builds a mesh that faces the camera of its picture, and the colour projection,
the placement and the brick step assume the character faces +z like the front picture. The mesh is therefore turned
about the up axis by the known whole number of quarter turns between the shape photo's camera and the front camera
(`left` 90, `back` 180, `right` 270 degrees; exact swaps and sign changes, no rounding), and the colour projection is told
the front direction (+z) instead of guessing it from the front photo, which is unreliable when that photo is the poor
view. With `front` (or without the option) nothing is turned and nothing is told: the old path.

`report.json` gets `shape_view` and `shape_turn_degrees` (only with the option), and `shape_views` is the chosen view;
`PROVENANCE.json` settings get `shape_view` (only with the option). One log line says which photo drives the shape.

## 3b: `--shape-views`

```
python images_to_bricks.py --views DIR --shape-views front,right --outdir OUT -- --target-studs 18
python images_to_model.py  --views DIR --shape-views front,left,back,right --shape-views-mode blend --output m.glb --height 0.3
```

**Backward compatible: existing commands give identical output.** Without `--shape-views` the code path is exactly the
old one (`TrellisShapeGenerator.generate` -> `run()`); `tests/test_images_to_model_multi_view_shape.py` pins the default
report (timings aside), meshes and log lines with the hashes recorded before 3a.

`--shape-views` takes 2-4 given photos, front included (the mesh faces the front photo, so nothing is turned and the
colour projection finds the front as before); it cannot be combined with `--shape-view`. All given photos still colour
the model. TRELLIS.2's `run()` takes one photo, so for this option the adapter calls the shape stages `run()` calls for
`1024_cascade` itself (sparse structure, cascaded shape latent, decode, fill holes; no texture latent, it is not used),
seeded like `run()`:

- `concat` (default): each photo's DINOv3 features at 512 and 1024 are joined along the tokens, `[1, photos * tokens,
  channels]`, with zeros as the negative condition. One model pass per step; the model was trained on one photo, so the
  joined condition is outside its training.
- `blend`: both samplers run the model once per photo and mix the velocities per voxel. Weight = softmax over the
  photos of 2.0 * (voxel position . direction to that photo's camera), the position centred on the occupied grid and
  scaled to [-1, 1]; TRELLIS grids are z up with the front camera at -y. One pass per photo per step (about N times
  slower). The weights sum to 1, so guidance per photo then mixed equals guidance on the mixed prediction.

Both ideas come from the ComfyUI community (visualbruno/ComfyUI-Trellis2, MIT: `get_cond(fusion_mode="concat")` and
its multi-view samplers with `blend_temperature`; cuzelac's multi-view refiner); the code here is written anew. An
open TRELLIS.2 pull request (microsoft/TRELLIS.2#104) ports TRELLIS 1's stochastic / multidiffusion modes instead;
they ignore the view names and are not used.

`report.json` gets `shape_views_mode` and, with `blend`, `shape_blend_temperature` (only with the option);
`shape_views` lists the photos. `PROVENANCE.json` settings get the same two keys. One log line:
`Shape from the front, right pictures together (concat); colour from: front, back, right`.

Result on a local four-photo test character whose front photo is taken from above (2026-12-27): neither mode is
adopted. Both build more width than one side photo (depth / length 0.44 concat, 0.32 blend, against 0.19), but the
mesh is an open, torn shell that the clean step cannot close, so the bricks fall apart (concat 46 of 68 pieces, blend
37 of 101). Concat's surface is shredded; blend gives the right outline and the best colour cover, and it is
re-checked after 4a closes the shell. Both meshes lie along x (the painter finds the front at -x), so the per-photo
predictions did not share the front photo's frame there.

Assumption the GPU run checks: TRELLIS.2 builds every photo's prediction in the same frame (the front photo's). If the
blend mesh comes out doubled or twisted, the per-photo predictions face their own cameras and blend needs per-photo
turns of the latents; concat is not affected by this.

## 4a: one solid that fits every photo

What the local real-photo tests showed (2026-12-27):

- A straight-on front photo at eye level, cut out cleanly, gives a closed TRELLIS.2 mesh on the default path: one
  watertight piece, a solid build, nothing falling off. Side photos then only colour it (a mirrored side photo can
  colour the unseen flank).
- A poor front photo (from above, or busy) gives an open, torn shell in every mode, the default path included (14-28
  pieces, up to 257,000 open edges, 177-191 bricks falling off). Closing gaps and filling adds only 1.1-1.6x the shell
  volume: the shell does not enclose a body.
- `--shape-views` (3b) needs photos of the same pose; with a sitting front and a standing side it tears the mesh.

So the side photos must reach the shape without TRELLIS combining them. 4a, behind a new option, after the shape model
and before the clean step:

1. Solid: voxelise the TRELLIS mesh and fill it; for a torn shell, fall back to the visual hull of all given photos
   (carve a voxel block by every silhouette).
2. Fit: for each given side or back photo, compare the solid's outline with the photo's silhouette (known camera);
   stretch length and depth to the photo's proportions, then carve away what lies outside the silhouette. The photos
   must show the same pose: a photo whose silhouette still does not match after stretching (IoU below a threshold) is
   skipped with a WARNING line, so it cannot cut the body apart.
3. Mesh the fitted solid (one watertight piece) and hand it to the clean step as today.

Success test: one watertight piece, every given photo's silhouette matched (IoU reported per photo; step 5 adds the
warning), no bricks falling off at 18 studs. The default path stays identical (option-only, as in 3a and 3b).

### Offline test before the code (2026-12-27, local test photos, no GPU)

- Sitting front + standing side, closed TRELLIS mesh: the side outline matches 0.70 after stretching (x0.97), so both
  sides are skipped at 0.75. Carving them anyway cuts 10 % of the body and lowers the front match (0.73 -> 0.71):
  carving only removes, it cannot add the missing legs. The visual hull of these photos matches 0.96 but is a blocky,
  wrong body, so a high hull IoU says nothing about the pose.
- Standing front + standing side (same pose), open TRELLIS shells (8 and 14 pieces): closing adds 1.0-1.14x volume;
  the shell's side outline matches 0.45-0.54 after stretching (skipped). The visual hull is one watertight piece with
  legs, match 0.98 on every photo; rounded by the shell's outline from above it keeps 0.96-0.97.

### What was built

```
python images_to_bricks.py --views DIR --shape-fit --outdir OUT -- --target-studs 18
python images_to_model.py  --views DIR --shape-fit --shape-fit-min-iou 0.7 --output m.glb --height 0.3
```

`shape_fit.py` (the decision, per-photo fit, visual hull, rounding, report and log lines) and `voxel_solid.py` (voxel
grid: outline in a photo fitted like `projection.compute_fit`, stretch, carve, mesh). The fit runs **after** the clean
step, not before: only the clean step says whether the mesh is closed (`watertight` and one piece), and the raw TRELLIS
mesh is not usable as a solid before it.

1. The cleaned mesh is turned by quarter turns so the front photo's camera stands at +z (front found like the painter:
   best outline IoU; known with `--shape-view`). Cameras: `assign_view_directions` for a +z front.
2. Closed mesh: filled with voxels (128 along the height); for each photo in view order: side photos (left, right)
   stretch the solid along z to their length / height; if the outline then matches at least `--shape-fit-min-iou`
   (default 0.75), the solid is carved by the silhouette (grown by 3 px) and only the largest piece is kept; else
   `WARNING: shape fit skips the <name> picture: its outline matches 0.69 < 0.75 after stretching (does it show the
   same pose?)`. No photo used: the mesh is kept as it is (`source: unchanged`).
3. Open mesh: a block as wide as the front photo and as long as the first side photo (relative to the height), carved
   by every photo (`source: visual_hull`), then cut by the mesh's outline seen from above when every photo still
   matches at least the minimum (`rounded_from_above`). No left / right photo: WARNING, mesh kept.
4. The solid is meshed (signed distance, light smoothing, marching cubes as in the clean step's rebuild), cleaned again
   (face limit, repair) and painted with the front direction known (+z); `fitted.ply` in the work folder.

`report.json` gets `shape_fit_min_iou`, `seconds.shape_fit` and `shape_fit` (`front_direction`, `min_iou`,
`closed_mesh`, `pictures` with `camera`, `iou_before`, `stretch`, `iou_after_stretch`, `used` per photo for a closed
mesh, `rounded_from_above` for the hull, `source`, `voxel_size`, `iou` per photo of the final solid, and `clean` of the
fitted mesh); `PROVENANCE.json` settings get `shape_fit_min_iou`, and its checks describe the fitted mesh. Log lines:
`Shape fit: one solid that matches the outlines of the front, left, right pictures`, then where the shape came from and
the match per photo, then any WARNING. Run on the saved cleaned meshes of the offline test: closed sitting/standing
mesh: all photos skipped, mesh unchanged (0.6 s); open standing shells: visual hull, one watertight piece, match
0.96-0.98 (2-3 s).

Limits: the photos must show the same pose; the hull cannot see that they do not (it always matches its own outlines),
the closed-mesh path can (skip rule). A cut-out that keeps furniture (a cushion next to the head) becomes part of the
hull: cut such photos by hand. Two side photos that are mirrors of each other add nothing to the hull.

GPU run (2026-12-27, local standing test set, closed TRELLIS mesh, 18 studs): the front photo carves the solid (match
0.79), both side photos are skipped (0.50 after x1.43: the side photo shows the head stretched forward and a raised
tail). The build is structurally sound with no single-stud footing (495 pieces; default path 509 pieces with one
footing left); the painter gets the front direction (+z) and the brick front comes out right. The published
`models/corgi/` model was made this way.
