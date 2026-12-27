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
| 3b | several photos into TRELLIS.2 (DINOv3 features joined, TRELLIS 1 multi-image style) behind a flag; adopt only if fit and bricks improve; affects Part B | Opus | not started | |
| 4a | closed, single-body mesh in `images_to_model/clean.py` so the voxeliser's `fill()` makes a solid model; no change in `mesh/voxelize.py` (ported code) | Opus | not started | |
| 5 | silhouette fit per photo in `report.json` and the log, warning below 0.75 | Sonnet | not started | |

Next step after 3a: **3b (Opus)**.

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
