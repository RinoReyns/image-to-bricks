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
| 4a | `--shape-fit`: one solid body that matches every given photo's outline: the TRELLIS mesh made solid, then carved and stretched by the side photos' silhouettes (known cameras); no change in `mesh/voxelize.py` (ported code) | Opus | not started | a good front photo gives a closed TRELLIS mesh, but its depth comes from one view; torn shells need the same solid step; see below |
| 5 | silhouette fit per photo in `report.json` and the log, warning below 0.75 | Sonnet | not started | |

Next step after 3b: **4a (Opus)**.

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
