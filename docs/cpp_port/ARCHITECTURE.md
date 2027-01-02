# C++ port: architecture

Plan and rules: `PLAN.md`. This file records what exists and which versions are pinned.

## Modules

What exists now, from the Python reference to the platforms CI runs on. Every step that adds, removes or renames a
module, a test program or a platform updates this diagram and the table below (PLAN.md 2.5).

```mermaid
flowchart TB
    python["Python package<br/>the reference"] --> tools["Parity tools<br/>recorder, report.py"]
    tools --> fixtures["Parity fixtures<br/>stages, numeric, random, colour,<br/>mesh, voxels, voxel grids,<br/>colour sampling, palette matching,<br/>gap fixes, colour clean-up,<br/>layer packer, figure packing,<br/>assembly edits, golden models"]
    subgraph lib["C++ library itb (cpp/, C++20)"]
        direction LR
        core["core<br/>options, consts, grid<br/>model + model file<br/>stock CSV loading, stock ledger"]
        mesh["mesh<br/>GLB loading (cgltf, json, stb PNG)<br/>node transforms, colours, texture<br/>centroid, rotate, scale<br/>subdivide, voxelise, fill<br/>downsample, reconnect<br/>hollow, surface<br/>shape edits"]
        numeric["numeric<br/>floor division, pairwise sum<br/>unique, bincount, convolve<br/>label, dilate, erode, fill<br/>EDT indices, gaussian filter<br/>random: numpy RandomState,<br/>CPython Random, area ** 1.5<br/>colour: OpenCV Lab both ways,<br/>float and uint8<br/>OpenCV k-means and RNG"]
        colours["colours<br/>closest point on triangles<br/>barycentric weights<br/>nearest triangles (nanoflann)<br/>mesh colours, face points<br/>sampled RGB, fills<br/>CIEDE2000, palette matching<br/>colour groups, regions<br/>gap, pinhole, corner fixes<br/>colour clean-up, trim rings"]
        analysis["analysis<br/>contact graph: parts, bridges<br/>2-D hull (qhull port)<br/>stability check, report rows<br/>build order, owned layers"]
        packing["packing<br/>layer packer, brick bands<br/>assembly, scores, issues<br/>retile setting, figure packing"]
        base["base<br/>stand, base pieces, layered base<br/>ties, layout, base fill"]
        instructions["instructions<br/>CSV writers: inventory,<br/>stock report, buy list, owned layers<br/>raster: RGB image, lines, polygons,<br/>text (stb_truetype), PNG<br/>views, layer maps, step pictures"]
        pipeline["pipeline<br/>build_model: GLB to model<br/>optimize_brick_placement"]
        numeric --> core
        mesh --> numeric
        colours --> mesh
        analysis --> numeric
        packing --> analysis
        base --> packing
        instructions --> analysis
        pipeline --> base
        pipeline --> colours
    end
    lib --> cli["itb command<br/>GLB to pieces, CSV, pictures, PDF"]
    lib --> capi["C API itb_capi.h<br/>itb_build, itb_last_error"]
    capi --> apps["Android app (Kotlin, JNI)<br/>iOS package and app (Swift)<br/>Python ctypes wrapper"]
    lib --> unit["Unit tests<br/>synthetic data"]
    lib --> parity["Parity tests<br/>Python vs C++, 0 differing<br/>(gaussian filter within 1e-12, D1;<br/>CIEDE2000 within 1e-5, D4)"]
    fixtures -.-> parity
    subgraph ci["CI on every PR, plus tidy, sanitizers, coverage, Doxygen,<br/>parity report in every test job"]
        direction LR
        windows["Windows<br/>MSVC"]
        linux["Linux<br/>gcc, clang<br/>x86_64 and arm64"]
        macos["macOS<br/>Intel"]
        android["Android<br/>emulator"]
        ios["iOS<br/>simulator"]
    end
    unit --> ci
    parity --> ci
```

| Module (target) | Folder | Python source | Contents |
|---|---|---|---|
| `itb::core` | `cpp/src/core`, `cpp/include/itb/core` | `consts.py`, `model.py` (part), `options.py`, `stock.py` (part) | units and the colour palette, `Grid3D<T>` (indexed [z, y, x]), `itb::Error`, `PlacedBrick` / `Accent` / `LegoModel` and their JSON text, the build options (`options.hpp`, header only), `clip_cell_range` (`cell_range.hpp`: Python slice bounds of a box range), the CSV reader and the stock loader (`csv_reader`, `stock`, `ordered_counter.hpp`), the stock ledger (`stock_ledger.hpp`: `Footprint`, `free_pieces`, `is_available`, `colour_has_stock`, `any_owned_colour`, `sizes_with`, `take_piece`; since P5.5 `take_brick` / `give_brick` with L pieces, `l_free`, `l_any_colour`), `plate_origin` and `front_stud` (`front_stud.hpp`, P5.5) |
| `itb::mesh` | `cpp/src/mesh`, `cpp/include/itb/mesh` | `mesh/loading.py` (`load_mesh`), trimesh's glTF loader and `apply_transform`; trimesh's `voxelized(pitch).fill()` (called by `mesh/voxelize.py`); `mesh/voxelize.py`; `mesh/shape_edits.py` (part), `mesh/drop_cells.py`, `mesh/ground_overhangs.py` | `load_mesh` (`glb_loading.hpp`): the scene node's transform in float64, vertex colours, texture coordinates, base colour factor and PNG texture (`triangle_mesh.hpp`: `TriangleMesh`, `Material`, `TextureImage`); `compute_bounds`; `Matrix4`, `multiply`, `multiply_chain`, `apply_transform` (`transform.hpp`); `compute_centroid` (`centroid.hpp`), `rotation_matrix_about_point` (`rotation_matrix.hpp`), `rotate_mesh`, `scale_mesh` (`mesh_edits.hpp`); `NodeTransform`, `local_matrix`, `scene_matrix` (`node_transform.hpp`); `decode_png_texture` (`texture.hpp`); `subdivide_to_size` (`subdivide.hpp`: `TriangleSurface`, `SubdivisionLimits`); `voxelize_subdivide`, `fill_voxel_holes` (`voxel_matrix.hpp`: `VoxelMatrix`, axis order [x, y, z]); `reconnect_pieces` (`reconnect.hpp`); `downsample_voxels` (`downsample.hpp`); `voxelize_mesh`, `hollow_to_shell`, `surface_mask` (`voxelize.hpp`: `VoxelizedMesh`); `thicken_thin`, `widen_joints`, `thicken_sheets` (`thin_parts.hpp`), `add_prop` (`prop.hpp`), `drop_cells_in_boxes` (`drop_cells.hpp`), `ground_overhangs` (`ground_overhangs.hpp`); private: `filled_cells.hpp` (reading cells and the cells of a box, shared by the shape edits), `gltf_json.hpp` (the numbers of the GLB's JSON in double), `cell_index.hpp` (cell indices and the matrix spanning them, shared by voxelising and downsampling) |
| `itb::numeric` | `cpp/src/numeric`, `cpp/include/itb/numeric` | numpy / scipy as the package calls them | identical results: `floor_div` / `floor_mod`, `pairwise_sum`, `count_values` / `bincount`, `convolve`, `label`, `binary_dilation` / `binary_erosion` / `binary_fill_holes`, `distance_transform_edt_indices`, `gaussian_filter` (within 1e-12, DEVIATIONS.md D1; see "Numeric replicas"); in `random/`: `LegacyRandomState` (numpy `RandomState`), `PythonRandom` (CPython `random.Random`), `random_double_53bit`; `power_three_halves` (Python's `area ** 1.5`); `PythonSet`, `python_hash`, `python_tuple_hash` (`python_set.hpp`: CPython's set order); in `colour/`: `OpenCvLabConverter` (OpenCV's `cvtColor` RGB->Lab and Lab->RGB of float pixels), `OpenCvByteLabConverter` (RGB->Lab of uint8 pixels), `opencv_cube_root` / `opencv_power` (OpenCV's own soft maths), `build_cubic_spline` / `interpolate_cubic_spline` (OpenCV's gamma spline), `opencv_srgb_to_linear` / `opencv_linear_to_srgb` and the table builders (OpenCV's Lab tables), the D65 constants (`opencv_colour_constants.hpp`); `opencv_kmeans`, `opencv_squared_distance`, `opencv_sum` (`opencv_kmeans.hpp`: OpenCV's `kmeans` with k-means++), `OpenCvRng` (`random/opencv_rng.hpp`: cv::RNG) |
| `itb::colours` | `cpp/src/colours`, `cpp/include/itb/colours` | `colours/colour_sampling.py` (part: P4.1a, P4.1b), `colours/palette_matching.py` (P4.2), `colours/gap_spurs.py`, `colours/pinholes.py`, `colours/corner_joins.py` and `fix_gaps_and_pinholes` of `mesh/shape_edits.py` (P4.3a), `colours/color_cleanup.py`, `colours/trim_snap.py`, `colours/surface_cleanup.py` (P4.3b, without `denoise_voxel_colors` and `unify_layer_regions`); trimesh's `triangles.closest_point`; scipy's `cKDTree` as `_surface_sampler` uses it | `closest_point_on_triangle`, `barycentric_weights`, `NearestTriangleFinder` (nanoflann; equal distances in proxy order, D3); `MeshColours`, `SampledRgb` (`mesh_colours.hpp`); `face_sample_points`, `sample_surface_rgb`, `VoxelFrame` (`surface_sampling.hpp`); `fill_from_nearest` (template), `fill_missing_data` (`fill_from_nearest.hpp`); `ciede2000`, `PaletteMatcher` (`palette_lab.hpp`); `enhance_colours`, `cluster_to_lego`, `map_regions_to_lego` (`palette_matching.hpp`; within 1e-5 for distances, D4); `open_gaps` (`gap_spurs.hpp`), `fill_pinholes` (`pinholes.hpp`), `join_corners` (`corner_joins.hpp`), `fix_gaps_and_pinholes` (`gap_fixes.hpp`: `FixedShape`); `despeckle`, `neutral_enclaves`, `dark_enclaves` (`colour_cleanup.hpp`), `snap_all`, `clear_strays`, `part_outline` (`trim_snap.hpp`), `smooth_lego_colours`, `absorb_small_colour_regions`, `recolour_from_neighbours`, `apply_colour_aliases`, `hand_painted_mask`, `apply_automatic_colour_cleanup` (`surface_cleanup.hpp`), `trim_ring_mask`, `snap_trim_to_rings` (`trim_rings.hpp`), `assign_voxel_colours` (`voxel_colours.hpp`, Gate P6); private: `cell_grid.hpp` (`CellGrid`, the filled cells the fixes edit one by one), `cell_masks.hpp` (`EditableGrid`, masks as lists of cells, the two tie rules of most common colours) |
| `itb::analysis` | `cpp/src/analysis`, `cpp/include/itb/analysis` | `analysis/stability.py` (`analyse_graph` P5.2, the rest P6.4); scipy's `ConvexHull` in 2-D (qhull 2020.2); `analysis/build_order.py` and `instructions/owned_layers.py` (P6.5) | `Contact`, `ContactList` (Python dict order), `Contacts`, `Bridge`, `ComponentSize`, `GraphAnalysis`, `analyse_graph` (`contact_graph.hpp`); `PlanePoint`, `HullEdge`, `qhull_2d_edges` (`qhull_2d.hpp`); `centre_of_mass`, `footprint_corners`, `support_hull`, `edge_direction`, `TipCheck`, `StabilityCheck`, `stability_check` (`stability.hpp`); `single_stud_footings`, `StabilityRow`, `StabilityRows`, `stability_rows`, `WEAK_STUDS` (`stability_rows.hpp`); `HangingGroup`, `UnsupportedPiece`, `find_hanging_groups`, `find_unsupported_pieces`, `every_piece`, `in_build_order` (`hanging_groups.hpp`); `Build`, `SubAssembly`, `plan_build`, `empty_build`, `is_blocked_from_above` and the queries `lowest_layer`, `top_layer`, `pieces_placed_directly`, `step_layers`, `is_waiting_for_attachment`, `subassembly_placed_on`, `is_in_place_before_layer`, `all_subassemblies`, `is_compact` (`build_order.hpp`); `LayerOwnership`, `ToBuyKey`, `to_buy_key`, `allocate_owned_pieces`, `ownership_by_layer`, `count_complete_layers_from_bottom` (`owned_layers.hpp`); private: `qhull_builder.hpp`, `qhull_facet_list.hpp` |
| `itb::packing` | `cpp/src/packing`, `cpp/include/itb/packing` | `packing/layer_packer.py` (P5.1); `packing/assembly.py`, `packing/retile_setting.py`, `packing/placement.py` (figure packing only) (P5.2); `packing/joint_retile.py`, `packing/tie_repair.py` (P5.3, `cleanup_small` P5.4); `packing/anchor_floating.py`, `packing/merge_plates.py`, `packing/cleanup.py`, the two passes of `packing/placement.py` (P5.4); `packing/l_pieces.py`, `packing/accents.py`, `packing/accent_merge.py`, the pass `_swap_in_l_pieces` of `packing/placement.py` (P5.5) | `pack_layer_staggered` (without and with a stock), `brick_band`, `harmonize_bands`, `Rect`, `PackedRect`, `ColouredCells`, `LayerBelow`, `PackStyle`, `BondPhase`, `StockUse`, `BuyRule`, `FallbackColour` (`layer_packer.hpp`); `Assembly`, `AssemblyCells`, `GrowRect`, `AssemblyAnalysis`, `LooseGroup` (`assembly.hpp`), `score`, `score_drop`, `find_issues`, `to_plates` (`structural_score.hpp`), `RetileSetting`, `is_not_worse` (`retile_setting.hpp`), `FigurePacker`, `pack_figure`, `packing_colours` (`placement.hpp`), `standard_sizes`; `sample_tilings`, `colour_tiling`, `RetileJob` (`joint_retile.hpp`), `repair`, `RepairTarget`, `RepairResult` (`tie_repair.hpp`); `anchor_floating_pieces`, `enumerate_tilings`, `anchor_sizes` (`anchor_floating.hpp`), `merge_plates` (`merge_plates.hpp`), `cleanup` (`cleanup.hpp`), `anchor_floating`, `merge_neighbour_plates`, `stability_score` (`repair_passes.hpp`); `find_l_candidates`, `l_demand`, `use_l_pieces`, `LSkipBox` (`l_pieces.hpp`), `swap_in_l_pieces`, `figure_box_to_grid` (`repair_passes.hpp`), `apply_accents` (`accents.hpp`), `find_mergeable_footprint`, `apply_merge` (`accent_merge.hpp`); private: `tie_candidates.hpp` (the tie and growth candidates of one issue), `cleanup_tiling.hpp` (the clean-up's tilings) |
| `itb::base` | `cpp/src/base`, `cpp/include/itb/base` | `base/stand.py`, `base_pieces.py`, `base_packer.py`, `base_layout.py` (no CSV reader), `base_ties.py`, `base_fill.py` (P6.1-P6.3) | `Plane<T>`, `add_base`, `base_visibility`, `base_zone_map`, `pack_base_with_plates`, `pack_layered_base`, `place_hand_built_base`, `place_stand`, `choose_placement`, `refill_base_layer`, `fill_base_from_spare_pieces` (Gate P6) (see "Base (P6.1-P6.3)") |
| `itb::instructions` | `cpp/src/instructions`, `cpp/include/itb/instructions` | `model.py` (`export_inventory_csv`), `stock.py` (`Stock.rows`, `write_report`), `instructions/owned_layers.py` (`write_ownership_csv`) (P7.1), the `PIL` calls of `fast_render.py` / `elevation.py` (P7.2), `view_sides.py`, `elevation.py`, `fast_render.py`, `build_maps.py` (P7.3), the picture functions of `outputs_handler.py`, `subassembly_pages.py` and `instruction_parts.py` (P7.4) | `CsvText`, `inventory_csv_text`, `report_rows` / `stock_report_csv_text` / `buy_list_csv_text`, `ownership_csv_text`, `write_text_file`; see "CSV writers (P7.1)"; `RgbImage`, `draw_rectangle`, `draw_line`, `draw_polyline`, `fill_polygon`, `Font`, `encode_png` / `write_png`, `write_binary_file`; see "Raster (P7.2)"; `view_sides`, `colour_rgb`, `render_view` / `save_elevations`, `iso_render`, `layer_map`, `draw_layer_below`, `draw_map_legend`, `draw_build_layer_map`; see "Views and maps (P7.3)"; `cells_coloured_by_pieces`, `layer_label`, `build_layer_pictures`, `isometric_view_pictures`, `cumulative_layer_pictures`, `subassembly_pictures`, `write_pictures`; see "Step pictures (P7.4)"; `Paragraph`, `Table`, `BlockRow`, `KeepTogether`, `lay_out_pages`, `parts_table`, `describe_build_plan`, `layer_page_flowables`, `pages_before_layer`, `instruction_story`, `write_instruction_pdf`, `write_pdf`; see "Instruction PDF (P7.5)" |
| `itb::pipeline` | `cpp/src/pipeline`, `cpp/include/itb/pipeline` | `pipeline.py` (`build_model`), `optimize_brick_placement` of `packing/placement.py` (Gate P6) | `BuildInput`, `build_model` (`build_model.hpp`), `optimize_brick_placement` (`placement.hpp`; above `packing` and `base`, which it calls both); `shape_edit_log`, `write_outputs`, `run_build` (P8.1); the console log lines of a build (`build_log.hpp`, P8.2, see "Build comparison and log comparison"); see "The whole build (Gate P6)" |
| `itb::cli` | `cpp/apps/itb`, `cpp/include/itb/cli` | `cli.py` (part) | the code of the program `itb` |
| `itb::capi` | `cpp/apps/capi`, `cpp/include/itb/capi` | none (new, P9.1) | the C interface `itb_capi.h`: `itb_build`, `itb_last_error`; `option_words`, `build_report_json` |

### Library dependencies (FX3, CL1)

An arrow of the diagram is a dependency kept only once: what a module reaches through another one (`packing` also uses
`numeric` and `core`, which `analysis` brings along; `pipeline` also uses `packing` and `mesh`) is not drawn. The
graph has no cycle: every header and source file of a module includes only its own module and the ones below it, and
`cmake --graphviz` shows the same edges. The `DEPENDS` of each module, written the way `itb_add_module` wants them
(a library before the libraries it depends on):

| Module | `DEPENDS` | Also links (third party) |
|---|---|---|
| `core` | `json` | |
| `numeric` | `core` | |
| `mesh` | `numeric` (private) | `cgltf`, `json`, `stb` |
| `colours` | `mesh numeric core` | `nanoflann` |
| `analysis` | `numeric core` | |
| `packing` | `analysis numeric core` | |
| `base` | `packing analysis numeric core` | |
| `instructions` | `analysis` | `stb_drawing`, `haru` |
| `pipeline` | `base colours packing mesh` | |
| `cli` | `mesh` | |

Why CL1 touched this: the macOS linker printed `ignoring duplicate libraries: libitb_analysis.a, libitb_core.a,
libitb_numeric.a` for the unit and parity tests. There was no include cycle. CMake keeps the order of a link list and
puts what the listed libraries bring along after it, so a list written alphabetically (`itb::core itb::numeric`, while
`numeric` depends on `core`) makes it repeat the library. `itb_check_link_order` (`cpp/cmake/ItbModule.cmake`, called by
`itb_add_module`, `itb_add_test` and the test libraries) now fails the configure step when a listed library depends on one
listed before it, or when a listed library is needed by a library that is only brought along (list that one too, or
leave the first one out). `add_subdirectory` goes from the lowest module up, so the check sees the dependencies of
every library it checks.

`core` is a folder, not a namespace: its content mirrors modules at the top of the Python package, so it lives in
`itb`. Sub-packages of Python get their own namespace (`itb::mesh`, `itb::colours`, ...).

The program `itb` (`cpp/apps/itb/main.cpp`) only prints what `itb::cli::run_command_line` returns, so the unit tests
run the program's code on every platform. `itb MODEL.glb [options]` builds the model the way `model_to_bricks.py` does
(`docs/BUILD_CPP.md`).

## GLB loading and cgltf

cgltf is header-only; `cpp/third_party/cgltf_implementation.cpp` compiles it into the third-party target
`itb::cgltf`, without our warnings and checks. v1.15, the newest release on 2026-12-05, has published CVEs (integer
overflows in `cgltf_validate()`, out-of-bounds accesses in `cgltf_accessor_unpack_floats()`) and no fixed release.
Neither function is called: `cpp/src/mesh/glb_loading.cpp` makes its own overflow-safe checks of every accessor it
reads, checks the node parents for loops and rejects sparse and compressed accessors (user's yes 2026-12-05). Look for a
newer release before reading more data with it. Dependabot may propose untagged commits of cgltf's default branch:
merge only a release tag.

### What the loader copies from trimesh (P3.1a)

`load_mesh` reproduces the vertices that `image_to_bricks.mesh.loading.load_mesh` returns, bit for bit (E0):

- **Scene walk:** only nodes reached from the nodes of the default scene count (no `scenes` means no nodes). The walk is
  last-in-first-out; a node reached twice is an error (cgltf refuses most of them already while parsing); more than one
  mesh node, or a mesh with more than one triangle list, is refused instead of dropped.
- **Node transform in float64** from the numbers of the JSON text (cgltf keeps float32, so `gltf_json.cpp` reads the
  JSON itself): `matrix`, then `translation`, `rotation` (normalised as trimesh's `quaternion_matrix` does, the squared
  norm summed in numpy's order for four values) and `scale`, each multiplied on the right; the matrices of the path are
  dropped when `max |m - I| <= 1e-8` and multiplied in `np.linalg.multi_dot` order (from the right).
- **`apply_transform`:** nothing happens when the spread (`ptp`) of `matrix - I` is below 1e-8 (trimesh's `util.allclose`
  is peak to peak, not max-abs); the winding is reversed when the linear part has a spread of 1e-6 or more and a
  negative determinant (a mirror).
- **Fused multiply-add:** `np.dot` of 4x4 matrices and of a matrix with a point goes through OpenBLAS, whose kernels add
  the products with fused multiply-add. `multiply` and `apply_transform` use `std::fma` for every product after the
  first, which gives the same bits (the nested parent / child case differed by one unit in the last place without it).
  The project's `-ffp-contract=off` stays: the fusing is written out, not left to the compiler.
- **Colours and material:** `COLOR_0` (normalised 8-bit RGB or RGBA; RGB gets alpha 255) only for a mesh without a
  material; with a material the mesh has `TEXCOORD_0` (V flipped in float32, then widened), the base colour factor
  (`round(clip(f * 255))`, ties to even) and the base colour texture. Refused with a clear error instead of reading it
  differently from Python: JPEG and any non-PNG image, 16-bit PNG, images behind a URI, textures with extensions (WebP),
  `KHR_materials_pbrSpecularGlossiness`, triangle strips, colours of another type or count.

### What rotate and scale copy from trimesh (P3.1b)

`rotate_mesh` and `scale_mesh` reproduce `image_to_bricks.mesh.loading`; the numpy details that decide the last bit:

- **Centroid:** the pivot is computed once, on the unrotated mesh. Centre of a triangle `((a + b) + c) / 3`, area
  `sqrt((c0^2 + c1^2) + c2^2) / 2` of the unfused cross product of `(v1 - v0)` and `(v2 - v1)`. `np.average` is a
  sequential sum of centre times area over the pairwise `np.sum` of the areas (`numeric::pairwise_sum`); a total area of 0
  gives the plain mean of the centres.
- **Rotation matrix:** built as trimesh's `rotation_matrix` (`cos` on the diagonal, plus the outer product times
  `1 - cos`, plus the skew matrix of `direction * sin`); the translation is `pivot - M3x3 * pivot` where the matrix-vector
  product is the fused order second, first, third (found by `notes/cpp_port/rotate_check_windows.py`). Angles in
  degrees times `pi / 180` (equal to `np.deg2rad`); an angle equal to 0 is skipped. X, then Y, then Z, each through
  `apply_transform`.
- **Sine and cosine:** `std::sin` / `std::cos`, deviation D2 (1e-9 mm for angles that are not multiples of 90 degrees).
- **Scale:** the larger of the X and Y extent (Python `max`) goes to `target * STUD_MM`; Z is stretched by the same factor
  times `STUD_MM / PLATE_MM`; then the lower bound moves to the origin (a second `compute_bounds`).

### What the voxeliser copies from trimesh (P3.2a)

`voxelize_subdivide` and `fill_voxel_holes` reproduce trimesh 5.2.2 `Trimesh.voxelized(pitch).fill()` (E0, no
deviation): only `+ - * /`, square roots and rounding half to even, so no platform library decides a bit.

- **Subdividing** (`remesh.subdivide_to_size`, max edge `pitch / 2`, at most 10 rounds, else `itb::Error` as trimesh's
  `ValueError`): each round finds the distinct edges, cuts every edge whose length `sqrt((dx^2 + dy^2) + dz^2)` is above
  the limit (not equal) at `(a + b) / 2`, and replaces each triangle by a template: one cut side `[a, p, c]`,
  `[p, b, c]`; two cut sides the corner `[p, b, q]` plus the rest cut along `a-q` when its squared length is `<=` that
  of `p-c`; three cut sides the four triangles of trimesh's `subdivide`. Triangles are stacked as trimesh does (whole,
  one cut, two-cut corners, first halves, second halves, three cut).
- **Edge order:** trimesh orders the distinct edges by numpy's row hashes; C++ sorts them. That changes only which
  number a midpoint gets, never a position, a template or a count, and only the set of marked cells reaches the
  matrix. The parity test compares the triangles as corner positions in a canonical order
  (`voxel_fixtures.py`, `_canonical_triangles`).
- **Marking:** every vertex, also one no triangle uses, marks `round(vertex / pitch)` (`std::nearbyint`); the matrix
  spans the marked cells, its origin is the smallest index times the pitch.
- **Axis order:** `VoxelMatrix` keeps trimesh's [x, y, z] (`GridShape::layers` counts x), because `downsample_voxels`
  (P3.2b) labels pieces and walks cells in that order; `voxelize_mesh` transposes to [z, y, x] at the end, as Python.
- **Fill:** `numeric::binary_fill_holes` with the six face neighbours (scipy's default structure).
- **Checks the Python code does not make:** a pitch that is not finite or not above 0, a mesh without vertices, a
  vertex that is not finite or too far out for an index, a triangle naming a missing vertex, a matrix too large for
  `std::size_t` are `itb::Error` (user's yes 2026-12-21).

### What downsampling and hollowing copy from voxelize.py (P3.2b)

`downsample_voxels`, `reconnect_pieces`, `voxelize_mesh`, `hollow_to_shell` and `surface_mask` reproduce
`image_to_bricks/mesh/voxelize.py` (E0, no deviation): integer counts, float64 products and comparisons, rounding half
to even.

- **Coarse cells:** each filled fine cell (C order, numpy's `argwhere`) goes to `rint((origin + i * fine_pitch) /
  pitch)`, each step its own float64 as in numpy; N = `round(pitch / fine_pitch)` (half to even); a count is compared
  as float64 with `threshold * N^3` (`counts >= needed`).
- **Early returns:** an empty fine matrix gives one empty cell at origin 0; no thin threshold, or a thin threshold at or
  above the threshold without a box, gives the thick cells (written as Python compares, `!(thin >= threshold && no
  box)`, so NaN does not return early).
- **Thin rule:** a cell passes with `thin_threshold * N^3`, inside the box (in the coarse grid [z, y, x], each range
  clipped by `clip_cell_range` as a Python slice) with `min(box_threshold, thin_threshold) * N^3` when the box has its
  own threshold; a passing cell is kept only when no thick cell is among its 26 neighbours (`binary_dilation` with the
  cube).
- **Reconnect:** Python's `_reconnect` loop in [x, y, z]: pieces of the kept cells labelled each round (six face
  neighbours, C order); in the first piece of the passing cells (by label) that holds two or more kept pieces, the
  biggest one (the higher label on a tie, Python's `max((size, label))`) is searched breadth-first from all its cells in
  C order, stepping only into that passing piece in `FACE_STEPS` order (+x, -x, +y, -y, +z, -z); the first kept cell of
  another piece ends the search and the path is kept; at most `MAX_RECONNECT_ROUNDS` rounds.
- **voxelize_mesh:** with supersample N > 1 voxelise and fill at `pitch / N`, downsample, pitch `(pitch, pitch,
  pitch)`; otherwise voxelise and fill at the pitch, pitch from the matrix; then [x, y, z] -> [z, y, x]. The fine cell
  count of Python's log line is returned (`VoxelizedMesh::fine_cell_count`); the CLI prints the lines (P8.1).
- **hollow_to_shell:** `binary_erosion` with the (1, 3, 3) cross, `max(1, shell)` times, cells outside the grid empty;
  a cell stays inside only when the layers above and below are filled; Python's `hollow=False` returns the grid, so
  that case has no call.
- **surface_mask:** a filled cell with an empty or missing face neighbour.
- **Checks the Python code does not make:** a pitch or fine pitch that is not finite or not above 0, a ratio that
  rounds to 0 fine cells per axis or is above 2^17 (N^3 must stay exact), and a cell too far out for an index are
  `itb::Error` (user's yes 2026-12-21).

### What the shape edits copy from Python (P3.3)

`shape_edits.py`, `drop_cells.py` and `ground_overhangs.py` of `image_to_bricks/mesh` (E0, no deviation), on the build's
grid [z, y, x]. Not here: `fix_gaps_and_pinholes` (P4.3), the printed lines and `format_box` (P8.1). Python's counts of
added cells are not returned: they are the difference of the filled cells.

- **Boxes:** Python slices (`clip_cell_range`), except the layers of `thicken_thin` and `widen_joints`: Python compares
  those as plain numbers, so a negative start means layer 0 and a negative stop selects nothing.
- **thicken_thin:** a filled cell in no filled 2x2 block of its layer gets its four side neighbours, also outside the
  box.
- **widen_joints:** layer pairs from the top of the box down; in each pair first the parts of the upper layer, then those
  of the lower one (`numeric::label` with the 2D cross, cells inside the box). A part of at most `MAX_JOINT_PART_STUDS`
  cells that touches the other layer by exactly one stud fills the first empty cell in (y, x) order beside that stud.
  Cells added by an earlier pair count for the later ones.
- **thicken_sheets:** the sheet test uses the grid as given; a plate outside the grid is left out.
- **add_prop:** the hanging cells of the lowest layer that has one; the nearest to their mean by `(y - mean_y)^2 +
  (x - mean_x)^2` in float64, the first on a tie. The post is moved inside the grid. When it is wider than the grid
  Python's start turns negative and wraps, which covers the whole axis up to twice its size; beyond that Python raises
  an IndexError and C++ an `itb::Error` (user's yes 2026-12-21).
- **drop_cells_in_boxes:** one box after the other; a cell in two boxes is listed for the first.
- **ground_overhangs:** gaps and columns are measured in the given grid; the fills keep Python's order and name the layer
  of the column cell whose colour they take (for P4.3).

### The voxel steps chained (Gate P3)

Every parity test above starts each stage from Python's recorded input. `VoxelChainFixture`
(`cpp/tests/parity/voxel_chain_fixture_test.cpp`) runs the voxel steps of `build_model` for the golden models on the
outputs of the C++ steps before them: `load_mesh` of the GLB file, `rotate_mesh`, `scale_mesh`, `voxelize_mesh` (pitch `STUD_MM`),
`ground_overhangs` when it is on, then `surface_mask` and `hollow_to_shell` of that grid. The inputs come from
`build_model.json` (build input and options), the expected grids from the stage files of the same case. A golden case
that turns on a step the chain does not run (thickening, sheets, prop, drop boxes, the cape gap) fails the test. The
P4.3 fixes of `fix_gaps_and_pinholes` are not run: they change no cell in the golden builds, which the recorded grid
after that stage shows.

### The colour steps chained (Gate P4)

`ColourChainFixture` (`cpp/tests/parity/colour_chain_fixture_test.cpp`) does the same for the colour steps: from the
voxel grid of the GLB file it runs `assign_voxel_colors` (`surface_mask`, `sample_surface_rgb` with the voxeliser's
origin and pitch, `fill_missing_data`, `enhance_colours` and `cluster_to_lego`, the trim rings with snapping,
`smooth_lego_colours`, `absorb_small_colour_regions`, the rings set again, `apply_automatic_colour_cleanup`,
`clear_strays`, `finish_colours`), then the cape gap when it is on and `fix_gaps_and_pinholes`, each on the C++
output before it. It compares the sampled RGB, the k-means ids, the ids of `assign_voxel_colors` and the grid and
colours after `fix_gaps_and_pinholes` for every golden case. A golden case that turns on a step the chain does not run
(thickening, sheets, the prop and its colour, region growing with `--color-groups 0`) fails the test. The golden
build settings, stage files and mesh loading of both chain tests are in `cpp/tests/parity/golden_build.hpp`.

### The packing chained (Gate P5)

`PackingChainFixture` (`cpp/tests/parity/packing_chain_fixture_test.cpp`) runs `optimize_brick_placement` as a whole
and then `apply_accents`, each step on the C++ output before it: `pack_figure`, the stand's pieces placed as they are
(the stand: `place_stand` of P6.1, C++ since P6), `repair` (ties and the 1x1 clean-up, the retile box shifted by
the stand), `anchor_floating`, `merge_neighbour_plates`, `swap_in_l_pieces`, then the accents on the model with its
front. It compares the pieces (as a set and in order), the stock ledgers and the model grid. The golden builds start
from the cells of their golden pack and take the stand's pieces from the tie_repair case `<model>_own`; the option
sets of the Python refactor's diff scripts (`run_diff.py`, `run_diff_extra.py`) are the cases of
`parity_data/packing_chain/` (`packing_chain_fixtures.py`). A build with a hand-built base (`base_layout.reimpose`,
P6) fails the test; the base fill from spare pieces (P6) comes after the compared pieces.

### The whole build (Gate P6)

`itb::pipeline::build_model` (`cpp/src/pipeline/build_model.cpp`) runs `build_model` of `pipeline.py` in its order:
`load_mesh`, `rotate_mesh` (only when a turn is set), `scale_mesh`, `voxelize_mesh`, the shape edits (`thicken_thin`,
`widen_joints` inside `--thicken-box`, `thicken_sheets`, `add_prop`), `assign_voxel_colours` on the solid grid, the
prop's colour, `carve_cape_gap`, `fix_gaps_and_pinholes`, `surface_mask` and `hollow_to_shell` (visible cells taken
before hollowing, fill cells = what hollowing removed), with a base `choose_base_margin` and `add_base` (the fill cells
shifted up and in), `optimize_brick_placement`, then the front, `apply_accents` and, with `--base-fill-colors` and a
stock, `fill_base_from_spare_pieces`. Printed lines come with P8.1; the debug and colour images are not ported (PLAN.md P7, user 2026-12-29).
`FullBuildFixture` (`cpp/tests/parity/full_build_fixture_test.cpp`) builds robot, frog and bear with the settings and
stock of their recorded build and compares the model file with the committed `build_model.model.json` byte for byte
and the stock ledger after the build with the recorded one; it writes the C++ model file to gtest's temporary folder
(`testing::TempDir()`, printed when the texts differ) for `compare_builds.py`.

### stb_image

stb has no release tags, so `cpp/third_party/stb` is pinned to one commit, the exception to the rule that submodules
are release tags (user's choice, 2026-12-20). The pin is the commit the submodule records; Dependabot may propose newer
ones: check what changed in `stb_image.h` before merging. `cpp/third_party/stb_image_implementation.cpp` compiles only the
PNG decoder, from memory, with a size limit (`itb::stb`). stb's PNG output equals Pillow's pixels for 8-bit PNG;
its JPEG decoder differs from Pillow by up to 3 levels in a few percent of the values, so JPEG is not read.

## Colour sampling (P4.1a)

`itb::colours` holds the parts of `colours/colour_sampling.py` that find the mesh point behind a sample point. Python
asks a scipy `cKDTree` of triangle centres for 16 candidates, gets the closest point on each candidate with trimesh's
`triangles.closest_point`, and takes the first candidate with the smallest distance.

- **Proxy triangles:** every n-th triangle, n = ceil(triangles / 300 000) (at least 1); the centre of each is
  `((a + b) + c) / 3` per axis (numpy's `mean(axis=1)`). Fewer than 16 proxies: as many candidates as proxies.
- **Candidates (`NearestTriangleFinder`, nanoflann 2.1.1, header-only, target `itb::nanoflann`, linked privately):**
  the 16 nearest centres by squared distance, the three squared differences added from x to z as cKDTree adds them;
  equal distances in proxy order (deviation D3). nanoflann keeps the first tied centre its tree reaches, so the finder
  takes the 16th distance from a k-nearest search, then every centre within it plus a slack of 2^-30 x the squared
  largest coordinate (far above the rounding of nanoflann's running distance to a box) from a radius search, and sorts
  those by (distance, proxy). The slack is a safety margin: no case can show it (CHECK_LESSONS.md).
- **Closest point (`closest_point_on_triangle`):** trimesh 5.2.2's regions in its order (corner A, collapsed triangle
  A = B as the segment AC, corner B, edge AB, corner C, edge AC, edge BC, inside), `tol.zero` = 1e-13. Because trimesh
  handles the collapsed triangle after corner A and overwrites it, the C++ code checks it first. The products
  `d1` .. `d6` are `np.dot(edge * vector, [1, 1, 1])`: products rounded, then added from the left.
- **Barycentric weights (`barycentric_weights`):** the five dot products are `_sum_of_products` of colour_sampling.py:
  products rounded, then added from the left (no `np.dot`, whose last bit depends on the CPU's OpenBLAS kernel; user,
  2026-12-24); determinant below 1e-8 gives (1, 0, 0).

The parity cases are in `parity_data/colour_sampling/` (`colour_sampling_fixtures.py`).

## Colour sampling (P4.1b)

`sample_surface_rgb` is `_sample_surface_rgb` without its printed lines (P8.1): the colour of every surface cell from
the mesh point closest to one of its exposed faces.

- **Face points (`face_sample_points`):** surface cells in C order, faces top, bottom, -x, +x, -y, +y; a face is exposed
  on the grid's border or next to an empty cell. Per axis `half = pitch / 2`, `centre = origin + index * (2 * half)`,
  `lower / upper = centre -/+ half`, `middle = (lower + upper) / 2` (not `centre`: they differ on decimal frames).
- **Best distance:** per face point the closest point of the 16 candidates (`NearestTriangleFinder`), distance
  `sqrt((dx^2 + dy^2) + dz^2)` (numpy's `norm(axis=1)` adds from the left), the first of equal distances. A cell keeps
  its best distance as a float32 and compares the next one in float64 with `<` (Python: `distance >= best: continue`),
  so an equal distance keeps the first face's colour and a distance within float32 rounding of the best does too.
  The batches of 2000 points do not change the result (points are handled in order). A mesh of one triangle with any
  face point is an error, as in Python (cKDTree returns no candidate axis for k = 1).
- **Colour (`MeshColours`, `_prepare_visual_data`):** a mesh with a material uses its base colour texture (none:
  error), otherwise its vertex colours (none: error). Texture: u and v are the corner coordinates weighted and added
  from the left (colour_sampling.py `_sum_of_products`: `uv.T @ bary` was a BLAS product whose bits depend on the CPU,
  changed by the user's decision 2026-12-24), wrapped as `np.mod(x, 1.0)` (a tiny negative value gives 1.0), pixel
  `[int((1 - v)(H - 1)), int(u (W - 1))]`, times the float32 factor `baseColorFactor / 255` (a factor whose RGB is
  all 0 or 1 is taken as 0..1 and multiplied by 255 first, as Python does). Vertex colours: `(w0 c0 + w1 c1) + w2 c2`
  in float64. Both truncated to uint8 as numpy's cast.
- **Fills:** `fill_from_nearest` copies, into each target cell outside the source, the value of the cell
  `distance_transform_edt_indices` (P2.3c) names; without a source the values stay. `fill_missing_data`
  (--missing-rgb) treats surface cells within RGB distance 28 of the grey as missing; Python's float32 norm is the
  square root of a whole number below 2^24, so the C++ code compares the whole squared distance with 784.

Parity cases: `parity_data/surface_colours/` (`surface_colour_fixtures.py`) and the stage `_sample_surface_rgb` of the
golden builds (recorded by `make_stage_fixtures.py`; the scipy k-d tree of the sampler is stored as its point count).

## Palette matching (P4.2)

`palette_matching.py` in C++: `itb::numeric::opencv_kmeans` with `OpenCvRng` (`numeric/opencv_kmeans.hpp`,
`numeric/random/opencv_rng.hpp`) and, in `itb::colours`, `PaletteMatcher` and `ciede2000` (`palette_lab.hpp`),
`enhance_colours`, `cluster_to_lego` and `map_regions_to_lego` (`palette_matching.hpp`; region growing in
`region_growing.cpp`). Every step is float32 as numpy runs it.

- **k-means (OpenCV 5.1.0 `kmeans`, `KMEANS_PP_CENTERS`, after `cv2.setRNGSeed(0)`):** cv::RNG is multiply-with-carry
  (`state = low32(state) * 4164903690 + high32(state)`, seed 0 becomes all ones). Criteria: epsilon `max(eps, 0)^2`,
  iterations clamped to 2 .. 100, K = 1 runs one attempt of 2 iterations. k-means++: first centre `next() % N`, then
  per centre 3 candidates drawn with `next_double() * sum`, each scored by the sum of the new nearest distances (floats
  added in blocks of 8, each block added to a double); the smallest sum wins. Distances are `normL2Sqr_`'s scalar
  float loop. Lloyd steps: nearest centre (the first of equal distances), centres as float sums times `1 / count`, an
  empty cluster takes the point of the biggest cluster farthest from that cluster's mean (the last of equal distances).
  Compactness: `cv::sum` of the double distances in blocks of 4; the attempt with a smaller compactness (`<`) wins.
  OpenCV reads a single row as one point per value, so fewer than 2 points is an `itb::Error` (Python fails too).
- **Lab and distances:** `rgb_to_lab` divides float32 RGB by 255 and runs the P2.5 converter; `ciede2000` follows
  Python's operation order with `std::` float functions (deviation D4: within 1e-5 of numpy). `nearest_colour_id`
  takes the first palette colour with the smallest distance among the allowed ids.
- **`enhance_colours`:** masked cells to Lab, L* clipped to 0 .. 100 and raised to 0.85 in double then rounded to
  float (Python `_float32_power`), a* and b* times 1.3, back to RGB, `clip(v * 255 + 0.5, 0, 255)` truncated to uint8.
- **`cluster_to_lego`:** features (L*, 2 a*, 2 b*) of the masked cells in C order; K = min(colour groups, distinct Lab
  rows); per group the float32 of numpy's float64 median of each channel; groups biggest first, equal sizes by label
  (Python `argsort(kind="stable")`); a dark neutral median (L* <= 52, chroma <= 20 by `hypot`) is Black when Black is
  allowed, else the nearest allowed colour; with a colour limit the most used colours are kept (first used first among
  equal counts) and the other groups are matched again among them.
- **`map_regions_to_lego`:** regions grown breadth-first from each unvisited filled cell in C order over the 6 face
  neighbours in Python's order, against the float32 running mean of the region before the cell's neighbours join;
  the distance is OpenBLAS's `sdot` (float products, double sum) rounded to float, then the float square root. A
  region smaller than `min_region_size` is coloured cell by cell.

Parity cases: `parity_data/palette_matching/` (`palette_fixtures.py`) and the stages `enhance_colors` and
`cluster_to_lego` of the golden builds robot, frog, bear and textured_robot.

## Gap, pinhole and corner fixes (P4.3a)

`fix_gaps_and_pinholes` of `mesh/shape_edits.py` runs on the coloured grid, so in C++ it lives in `itb::colours`
(`gap_fixes.hpp`; `itb::colours` depends on `itb::mesh`, not the other way round), with the three rules it calls:
`open_gaps` (`gap_spurs.hpp`), `fill_pinholes` (`pinholes.hpp`) and `join_corners` (`corner_joins.hpp`). Everything
is integer: E0, no deviation. The printed lines come with P8.1; `FixedShape` returns what each fix did.

- **`open_gaps`:** a spur has exactly one side neighbour, nothing directly above or below, and emptying it alone gives
  its layer more 8-connected parts (`label` with the 3 x 3 square). Every cell is judged on the given grid.
- **`fill_pinholes`:** along x, then along y; per direction the silhouette, its holes (`binary_fill_holes` minus the
  silhouette, labelled with the cross) of at most N pixels, and the 26-neighbour counts of the grid before this
  direction's cells. Pixels in C order; the depth with most filled cells in the four neighbouring lines of sight (read
  in the grid as it is filled), then most neighbours, then the lowest; a line whose cells have no neighbour stays open.
- **`join_corners`:** layer by layer, the first filled cell in C order with a filled diagonal neighbour towards +y+x,
  then +y-x, both cells between empty, other side-connected part (cross), smaller part at most N cells, and one
  face-connected body in the layers up to 2 below and above. Of the two cells between, the one in the next row wins
  only with more face neighbours. Then the layer is searched again.
- **`fix_gaps_and_pinholes`:** gaps, pinholes, corners, overhangs, drop boxes, each on the result of the one before;
  new cells take the colour of the nearest cell filled before and after (`fill_from_nearest`), grounded cells the
  colour of their column's lowest cell, empty cells 0. With every fix off the inputs come back unchanged.

Parity cases: `parity_data/gap_fixes/` (`gap_fix_fixtures.py`) and the stage `fix_gaps_and_pinholes` of every golden
build (on the golden builds the three rules change no cell: the synthetic cases carry them).

## Colour clean-up (P4.3b)

The rules of `colours/color_cleanup.py`, `colours/trim_snap.py` and `colours/surface_cleanup.py` that the pipeline
runs, in `itb::colours`. `denoise_voxel_colors` and `unify_layer_regions` are not ported (module constants keep them
off), nor the region overrides of `apply_color_overrides` (the pipeline passes none). Every decision compares counts;
the one float is the float32 palette chroma of `neutral_enclaves` (`std::hypot`, as numpy; no palette colour lies
near the limit 12). E0, no deviation. The printed lines come with P8.1; each rule returns what it changed.

- **Ties:** `Counter.most_common` keeps the first seen of equal counts (`most_common_first_seen`: smoothing, votes,
  despeckle); `np.unique` + `argmax` the lowest id (`most_common_lowest`: absorbing). Smoothing reads face neighbours
  in the order -z, +z, -y, +y, -x, +x, the votes of `recolour_from_neighbours` +z, -z, +y, -y, +x, -x.
- **`smooth_lego_colours`, `absorb_small_colour_regions`:** every pass and every colour reads the colours before it
  (no cell sees a neighbour changed in the same pass); regions face- or 26-connected (`RegionConnectivity`).
- **`despeckle`:** up to three passes, layer by layer; a patch takes the most common colour of its ring (cross
  dilation) only with at least two ring cells and none of its own colour, and no locked cell; later patches of the
  same layer read the colours already changed.
- **`neutral_enclaves`, `dark_enclaves`:** shares of the border as counts in double against 0.9 / 0.7 (`>=`, exact on
  9/10 and 7/10); neutral cells take the nearest colourful cell (`fill_from_nearest`).
- **Trim rings:** `trim_ring_mask` per 26-connected cluster tries its layers by cell count (stable, lower first),
  the busiest part (cross) of the layer, its outline; `snap_all` gives a ring-less feature the outline of the part under
  it in the nearest ring layer (gap at most N, lower on equal gaps) when the areas are similar, the part is free and
  the feature joins the part's body; `visible_bands` widens rings to the surface of their parts; stray trim cells take
  the nearest non-trim surface colour.
- **`apply_automatic_colour_cleanup`:** neutral, dark, despeckle in that order, trim and painted / accent cells
  locked (`hand_painted_mask` clips the boxes as Python slices).

Parity cases: `parity_data/colour_cleanup/` (`colour_cleanup_fixtures.py`, scenes in `colour_cleanup_scenes.py`) and
the stages of these functions in every golden build.

## Hand edits (P4.3c)

The hand-made colour edits of `colours/fur_ovals.py`, `colours/hand_edits.py` and `colours/cape_carve.py`, and the
last colour step that applies them (`_finish_colours` of `colour_sampling.py`), in `itb::colours` (`fur_ovals.hpp`,
`hand_edits.hpp`, `cape_carve.hpp`). Everything is integer apart from the share of `back_direction`, a count divided
by a count in double (correctly rounded on every platform): E0, no deviation. The printed lines and the debug picture
of the cape carve come with P7 / P8.1; the results carry what each edit did.

- **`band_index`:** Python now computes the band in exact integers (P4.3c, before: float64 `np.hypot`, the platform's
  libm): offsets and sizes doubled, so `(2 (z - centre))^2 (2 half_h)^2 + ...` against `(2 half_z)^2 (2 half_h)^2`, the
  band `isqrt(n^2 numerator / denominator)`, capped at n - 1. C++ does the same in 64 bits; a box side above 2048
  cells or more than 256 colours is an `itb::Error`. Offset and doubled size always differ in parity, so no cell lies
  exactly on the rim: the `>` of the rim test and the cap cannot act.
- **`apply_front_ovals`:** oval after oval; the fur (cells of the oval's colours) is taken before each oval; per
  front-view cell inside the oval, the first unbroken run of at most `wall_cells` filled cells seen from the front is
  painted when its first cell is fur. `front` none is "-y"; other text is an `itb::Error`.
- **`apply_paints`:** paint after paint, the surface cells (or with --paint-deep every filled cell) in the box, the box
  clipped as Python slices (`clip_cell_range`). `paint_front_ovals` paints `max(1, shell)` cells deep.
- **`carve_cape_gap`:** layers `int(n * from)` .. `int(n * to)` (truncated); heights giving layers below 0 or above
  the grid are an `itb::Error` (Python wraps or fails on them). The back side is the first of y-, y+, x-, x+ with the
  highest share of the carve colour among cells exposed to it (empty neighbour or grid border). On every line from the
  back: first filled cell, then `CAPE_THICKNESS + CAPE_GAP + CAPE_MIN_BODY` filled cells, the first of the cape colour:
  the gap cell is removed (colour 0). New surface cells copy the nearest cell that was on the surface, is not kept cape
  and is still filled.
- **`finish_colours`:** hidden filled cells copy the nearest surface colour, then --color-alias, --front-oval, --paint.

Parity cases: `parity_data/hand_edits/` (`hand_edit_fixtures.py`; the band table stores only the bands, the C++ test
walks the same boxes) and the stage `_finish_colours` of every golden build (no golden build uses ovals, paints or the
carve: the synthetic cases carry them).

## Layer packer (P5.1)

`packing/layer_packer.py` in `itb::packing` (`layer_packer.hpp`), and the ledger half of `Stock` that it needs in `itb`
(`stock_ledger.hpp`). A layer is a `Grid3D` of one layer ([1, y, x]). The scores are sums of areas and multiples of 0.5
in double, exact on every platform: E0, no deviation.

- **`pack_layer_staggered`:** anchors in scan order (visible cells, then hidden ones; rows, then columns; from the far
  corner when flipped); at each remaining anchor every size of the list (Python's `_SIZES`, or `sizes_with` of the
  stock) that fits on remaining cells and whose visible cells have one colour is a candidate. The best is kept per key
  (not owned, tier): six slots, the first filled one wins, so owned beats bought, then the lowest tier (ok, off the
  brick bond, thin strip), then the highest score; a later size needs a strictly higher score. `STAGGER` (always on in
  Python) is not a setting. The two overloads are Python's `stock_use=None` and a `StockUse`; the stock is held by
  value in `StockUse` and changed in place (Python gives a fork).
- **Score:** area, + 1.5 per extra distinct piece below (Python's `np.unique` of the ids, -1 left out), or - (2 + 0.5 *
  area) when the one piece below has exactly this footprint.
- **Stock:** a rectangle over hidden cells only takes `any_owned_colour` (most free pieces, the first kind of `have` on
  a tie), else the fallback (one colour, or the colour of the rectangle's first cell in a [1, y, x] grid; a WILD there
  is used as a colour, as in Python). A piece may be bought only in a standard size, and under `WHEN_COLOUR_EXHAUSTED`
  only for no colour or a colour without free pieces. Every chosen piece with a colour is counted in `Stock::used`.
- **`harmonize_bands`** returns the changed colours and the count Python prints (the line comes with P8.1).

Parity cases: `parity_data/layer_packer/` (`layer_packer_fixtures.py`, scenes in `layer_packer_scenes.py`): synthetic
layers and every layer of the golden robot, frog and bear (the cells and colours of the stage
`optimize_brick_placement`), each packed over the pieces packed below it; `make_stage_fixtures.py` writes them after
the golden packs, from those packs. A stock is two int64 arrays of (height, long side, short side, colour, count) rows,
the pieces an int32 array of (x, y, width, depth, colour or -1); a layer below names only the pieces under the layer.
One golden case holds every layer of a model (rows start with z): it names the golden pack and stage
(`golden_case`, `stage`) and `stock.csv` (`stock_file`) instead of copying them, and the C++ test reads both and packs
each layer over Python's pieces of the layer below, so every layer is checked on its own. A band case holds the bands
of every layer of its grid. Inputs that are None and style flags that are False are left out. 163 cases, 2 248 lines.

## Assembly, retile setting and figure packing (P5.2)

`packing/assembly.py`, `packing/retile_setting.py` and the figure part of `packing/placement.py` in `itb::packing`;
`analyse_graph` of `analysis/stability.py` in the new module `itb::analysis`. All integer: E0, no deviation.

- **Contact graph (`itb::analysis`):** one `ContactList` per piece, in Python's dict order: setting a contact again
  keeps its place, a removed one comes back last. `analyse_graph` is Tarjan's bridge search, iterative, walking the
  lists in that order; components are numbered by their first piece, the main one is the first largest. Bridges come
  in Python's order with the size of the child's side.
- **`Assembly`:** the pieces (a removed one leaves an empty slot), the owner of every cell, the contacts (studs shared
  with the pieces above and below), the filled grid and the fill cells if given. `add`, `remove`, `grow` keep all of
  them in step; between `start_log` and `stop_log` every change is logged and `rollback` undoes it in reverse. With an
  attached `Stock`, adding takes the piece and removing gives it back (`take_brick` / `give_brick`; an L piece in
  `l_used` since P5.5). A box that runs past the grid is clipped as numpy slices are (`cell_box.hpp`).
- **Scores (`structural_score.hpp`):** `score` (loose pieces, loose groups, weak joints and their pieces, footings) and
  `score_drop` (the same after dropping loose groups up to `drop_max`, plus the orphan pieces) compare as tuples;
  `find_issues` lists footing, loose and weak issues in Python's order; `to_plates` splits a piece into plates.
- **`RetileSetting`:** the grid shape, the sizes, a score function and the stock; `is_not_worse` compares two scores
  as Python's lists (throws on a length mismatch).
- **Figure packing (`placement.hpp`):** `pack_figure` runs `harmonize_bands` (if on), `packing_colours` (hidden cells
  any colour, base cells hidden any colour, the stock), then `FigurePacker::pack_figure_bands` or, with prefer bricks,
  `pack_bricks_all_phases_then_plates`; it returns the pieces, the counts (bricks, plates, bridged, stacked) and the
  printed lines. The stand (base layers) is P6, the passes after packing P5.3-P5.5.

Parity cases: `parity_data/placement/` (`placement_fixtures.py`) packs the cells of the stage `optimize_brick_placement`
of robot, frog and bear with their own setting and one setting switched each, plus five seeded grids; a golden case
names the pack, stage and `stock.csv`. `parity_data/assembly/` (`assembly_fixtures.py`) runs a seeded edit script of
60 steps on the final pieces (read from the pack) and on the figure pieces (stored) of each model, and has four small
scenes for bridges, footings, the main-part tie and loose groups; each case checks the result and both scores after
every step, then the contact graph in list order, the analysis, the issues, the pieces, the grid and the stock.
33 cases, 696 lines.

## Joint re-tiling and tie repair (P5.3)

`packing/joint_retile.py` and `packing/tie_repair.py` (the 1x1 clean-up `cleanup_small` came with P5.4) in `itb::packing`; CPython's set order in `itb::numeric`. All integer: E0, no deviation.

- **Set order (`python_set.hpp`):** `PythonSet<Key>` (an int or a tuple of ints) stores its items with CPython's hash
  (`python_hash`: modulo 2^61 - 1; `python_tuple_hash`: the xxHash of `tuplehash`) in a table that probes, fills and
  resizes as `setobject.c` of CPython 3.12 / 3.13 does; `in_order` lists the items as `for item in set` does and
  `copy_of` is `set(other)` (`set_merge`). Only additions: tie_repair.py never removes from these sets.
- **Tilings (`tilings.cpp`):** `sample_tilings` draws up to `count` different tilings of a region (the greedy one
  first, then `PythonRandom::choices` weighted by area ** 1.5); `colour_tiling` gives each rectangle its majority
  colour within a recolour budget.
- **`RetileJob` (`joint_retile.cpp`):** for the biggest weak joint or footing (inside an optional box), re-tiles
  windows of 1 to `reach` studs around the joint, the layer above before the one below, scoring each tiling with
  `score_drop` and the ledger on the `Assembly` log and rollback; the best that beats the score is kept.
- **`repair` (`tie_repair.cpp`, `tie_candidates.cpp`, `tie_region.cpp`, `tie_growth.cpp`):** phase by phase (ties
  without recolouring plus growth into the fill cells, ties recolouring up to the budget, the joint re-tiling) the
  biggest open issue is fixed by the first ranked candidate that improves `score`; with a stock, first only candidates
  that keep every owned piece in use. Then loose groups up to `tie_drop_max_pieces` are dropped and, with a stock,
  three equal stacked plates become a brick when the ledger prefers it. `RepairResult` holds the pieces, the grid, the
  counts, the dropped pieces, the merges and the scores before and after (the report lines are P8.1).

Parity cases: `parity_data/tie_repair/` (`tie_repair_fixtures.py`) repairs the pieces optimize_brick_placement hands to
`repair` in robot, frog and bear (the figure, packed by the test from the golden pack, plus the stand's stored pieces)
with the build's options and five switches, four seeded scenes that store their cells and pieces, the tilings of three
drawn regions with the standard and the stock's sizes, and the order of drawn CPython sets; since P5.4 also two block
scenes for the clean-up (`CLEANUP_SCENES`). 32 cases, 624 lines.

## Anchoring, plate merging and the 1x1 clean-up (P5.4)

`packing/anchor_floating.py`, `packing/merge_plates.py`, `packing/cleanup.py` and the passes `_anchor_floating` and
`_merge_plates` of `packing/placement.py` in `itb::packing`. All integer: E0, no deviation.

- **Cells (`itb/core/piece_cells.hpp`):** `Stud`, `piece_cells` (the studs of a piece, an L piece without its notch)
  and `owner_grid` (the piece index of every cell); `itb::analysis::build_contacts` builds the contact lists of a
  piece list as `l_pieces.build_contacts` does.
- **`anchor_floating_pieces` (`anchor_floating.cpp`):** each floating 1-plate piece, lowest first, is re-tiled
  together with a supported side neighbour (at most `max_neighbour_plates` tall) over a region of at most 16 studs;
  `enumerate_tilings` lists up to 400 exact tilings (an iterative search from the first free stud), the one with the
  fewest pieces and then the fewest 1x1 that rests on the layer below wins, if the stability score gets no worse.
  `anchor_sizes` is Python's `sorted(set(sizes) | set(ANCHOR_EXTRA_SIZES), key=-area)` (`PythonSet::update`).
- **`merge_plates` (`merge_plates.cpp`):** in sweeps until none merges, each plate (smallest, then lowest first) tries
  its groups of three and then two same-layer plate neighbours; a group becomes one plate when it is a rectangle of an
  allowed size, its visible cells keep one colour, the stock buys nothing more and the score gets no worse.
- **`cleanup` (`cleanup.cpp`, `cleanup_tiling.cpp`):** each 1x1 piece with its same-colour neighbours (two rings, at
  most 30 cells) is re-tiled by the best of the eight mirrored searches that has fewer 1x1 or fewer pieces; it is kept
  when the aligned seams and exact stacks in a window around the group grow by no more than the allowance, the stock
  keeps its owned pieces and buys nothing more, and no field of the structural score grows (log and rollback).
- **Passes (`repair_passes.cpp`):** `stability_score` (loose pieces, weak bridges, single-stud footings) and the
  setting each pass gets from the build's grid, visible cells, base layers, hang_min and stock.

Parity cases: `parity_data/anchor_merge/` (`anchor_merge_fixtures.py`) runs both passes on Python's pieces after each
golden repair case of the tie_repair pack (named, not copied) and on six seeded block scenes, and stores the order of
the sizes the anchoring tries. 29 cases, 423 lines.

## L pieces and accents (P5.5)

`packing/l_pieces.py` (without the printed lines and the demand table, P8.1), `packing/accents.py`,
`packing/accent_merge.py`, the pass `_swap_in_l_pieces` of `packing/placement.py` and `plate_origin` / `front_stud` of
`model.py`. All integer: E0, no deviation.

- **Ledger (`stock_ledger.hpp`):** `Stock::l_used` counts the placed L pieces (height, colour); `take_brick` /
  `give_brick` take and give back any piece (an L piece in `l_used`, a key at 0 is dropped as in Python),
  `l_free` and `l_any_colour` (the owned colour with the most left, ties to the first listed). `owned_used` and
  `need_total` count L pieces too. The assembly's attached stock now follows L pieces (P5.2 threw).
- **`l_pieces.cpp`:** every 2x2 box (1 or 3 plates high) around a piece of at most two studs, each notch, is a
  candidate when the pieces covering its three studs lie inside it, number at least two, none touches a skip box and
  their visible cells have at most one colour; the colour is that one, else the owned L colour with the most left.
  Candidates sort by (-gain, hidden only, z, y, x, notch); the swaps go best first, each when none of its pieces was
  swapped, an L of its colour is still free and the stability score gets no worse. `l_demand` is the same search
  without a stock. Python's set of seen placements is a `std::set` (only membership is used).
- **`accents.cpp`, `accent_merge.cpp`:** each accent takes the highest one-plate rectangle of its size (and colour)
  in its box, else smaller plates of one colour that fill a footprint exactly are merged into one (layers from the
  top, corners row by row, the orientations in CPython's set order: `PythonSet`); the note's `{front_stud}` becomes
  the plate's stud nearest the front in base-plate coordinates; the stock gives back the old plate and takes the
  accent, and an owned special piece raises `have` to the specials' count.
- **Note for P6:** the C++ `Stock` has no `_by_size` index, so a `have` key the accents add is seen by
  `any_owned_colour` at once; Python's index does not see it. No later step of the build reads it today.

Parity cases: `parity_data/l_accents/` (`l_accent_fixtures.py`, the scenes in `l_accent_scenes.py`) runs the L pass on Python's pieces after each
anchor_merge case of the golden variants (named, not copied; with the extra owned L pieces of `l_rich` and a skip box),
two seeded block scenes (a brick L, gains up to 5, stability refusals, a skip box beside an L), the accents on the
finished pieces of each golden model (robot also with other fronts and without a stock) and four merge scenes. 36
cases, 697 lines.

Gate P5 cases: `parity_data/packing_chain/` (`packing_chain_fixtures.py`) holds the 8 option sets of `run_diff.py` and
`run_diff_extra.py` (robot.glb, stock.csv): the cells `optimize_brick_placement` got, the settings that differ from
`BuildOptions()` (groups hold only their changed fields; the C++ test lays them over the defaults), the stand's pieces,
the stand's layers of the grid where the layered base changed them, and the pieces after the accents with the
ledgers. The model grid is not stored: it is exactly the cells of the pieces (the writer checks that). 8 cases, 305
lines.

## Base (P6.1-P6.3)

`itb::base`: `stand.py` (+ the RandomState waves of the zones), `base_pieces.py`, `base_packer.py`, `base_layout.py`
(without `load_layout`), `base_ties.py`, `base_fill.py`; `choose_base_margin` came with P6.4 (it calls
`stability_check`).

- **`plane.hpp`:** `Plane<T>` is a mutable [y, x] array (`at` / `set` / `fill(Rect)` / `is_full(Rect)`, throws outside),
  `visit_rect`, `layer_of`, `transposed`, `to_grid`; the stand code works in planes and packs a transposed copy for
  the transposed variants.
- **`stand.cpp`, `stand_zones.cpp`:** `add_base` pads the figure arrays, finds the footprint, the outline (rounded
  corners), fills the stand layers, paints the zones (`base_zone_map`: ponds and paths from `LegacyRandomState`) and
  marks the visible studs (`base_visibility`).
- **`base_pieces.cpp`:** `pack_base_with_plates` tries 16 variants (thin-strip guard, parity shift, bond phase,
  transposed), keeps the fewest loose pieces, fewest bought, fewest pieces, then re-tiles loose plates with their
  touching neighbours (20 variants, up to 30 rounds). `loose_base_pieces` is the contact graph of the figure plus the
  stand (`base_stand.cpp` holds it with `place_stand`, `place_hand_built_base`, `pack_layered_base_with_report`).
  `place_stand(FigurePacker&, BaseOptions)` is the stand step of `optimize_brick_placement`; since P6.4 the tip angle of
  a layout placement is `stability_tip_angle` (`stability_check` of the figure on the stand).
- **`base_packer.cpp`, `base_ties.cpp`, `base_tie_layer.cpp`:** the layered base: full layers in 8 scan orders, sparse
  tie layers (seam and foot requirements, greedy cover, repair, four area caps).
- **`base_layout.cpp`:** `choose_placement` (feet on top plates, best rounded tip angle, nearest the centre),
  `untied_seams` (Python's message text), `register_special_pieces`, `reimpose`.
- **`base_fill.cpp`:** `refill_base_layer` / `fill_base_from_spare` (two tilers, two regions). `_bought_sizes` sorts a
  Python set by `(-area, colour)` only; `PythonSet` with `python_tuple_hash_of_hashes` keeps CPython's order.
- **Stock quirk (not copied):** Python's `Stock._by_size` index is built once, so a `have` key added by
  `register_special_pieces` is invisible to `any_owned_colour`; the C++ scan of `have` sees it.

Parity cases: `parity_data/base_layout/` (`base_layout_fixtures.py`, 3 cases, 76 lines), the stand checks read the
goldens and `packing_chain` (stand pieces, stand layers, `filled_base` and `used_filled` after the base fill).
`FigurePacker` got read accessors (`rects`, `grid`, `colours`, `base_layers`, `stock`).

## Support hull and stability check (P6.4)

`analysis/stability.py` in `itb::analysis`, and the 2-D convex hull it gets from scipy.

- **Why a qhull port and not any convex hull:** Python's `stability_check` takes the nearest hull edge with
  `np.argmin`, so on equal distances the first edge in scipy's order wins, and that edge names the side the model tips
  to ("low x" etc.). The order and the bits of `ConvexHull(points).equations` are qhull's: they depend on its
  incremental build (initial triangle, furthest point first, merges of coplanar new facets that keep the old facet's
  hyperplane). A textbook hull gives the same area and inclusion but another order and other last bits.
- **`qhull_2d_edges` (`qhull_2d.cpp`, `qhull_add_point.cpp`, `qhull_merge.cpp`, `qhull_search.cpp`,
  `qhull_facet_list.cpp`):** qhull 2020.2 (`libqhull_r`) with scipy's options `i Qt` and qhull's defaults (C-0
  pre-merge, ZEROcentrum), function by function; each function's comment names the qhull function. The facet list keeps
  qhull's list pointers (`facet_next`, `newfacet_list`, `visible_list`) because the order of the edges is the list
  order. The roundoff constants (`DISTround`, `MINvisible`, `MAXcoplanar`, `MINoutside`, `NEARzero`) and
  `max_outside` follow qhull, including the three places that raise `max_outside` (findhorizon, partitionpoint's
  coplanar branch, the leftovers of partitionall) and `qh_findbestnew` after a merge.
- **Not covered (throws `itb::Error`):** fewer than 3 points, all points on a line, a cone with other than two new
  facets, and other merge kinds than the coplanar-horizon cycle (a qhull trace of 1 674 pre-merge cases had none).
  More than 50 merges (qhull's factor 2 in the search distances) is ported but no test reaches it; footprints reach
  about 4 merges.
- **Checked against scipy 1.18.1** (`ConvexHull(points).equations`, bit for bit, cloud): about 80 000 point sets
  (random, repeated and collinear points, square boundaries, lattice rings up to 48 004 points), 0 differing. The
  footprint corners (`footprint_corners`: each filled cell of the bottom layer gives its four corners in C order,
  times 8 mm) have many collinear and repeated points, so merges are common.
- **`stability.cpp`, `stability_rows.cpp`:** the centre of mass (cells above the base), the nearest edge (first of
  equal distances), `edge_direction` (`|nx| >= |ny|` first), the tip angle `atan2(d, z)` in degrees and the extra
  margin; `stability_rows` gives the report rows (disconnected parts, weak joints, single-stud footings) that the
  printed report of P8 turns into text. `l_pieces.stability_score` and `choose_base_margin` use the same code.

Parity cases: `parity_data/stability/` (`stability_fixtures.py`, 8 cases, 396 lines: robot, frog and bear by name from
the golden packs, and five scenes: parts and joints, a model that tips over, the centre on an edge, equal edges, an
empty bottom layer). Values that pass `atan2` or `tan` are stored with 12 digits (the platform's libm), the rest
exactly. `PackingChainFixture` runs a hand-built base (`hand_built_base`, a 2-layer 12 x 10 layout written by the tool).

## Build order and owned layers (P6.5)

`analysis/build_order.py` and `instructions/owned_layers.py` in `itb::analysis`. All integer and text: E0.

- **Pieces are indices.** Python names a piece by its identity (`id(piece)`, `is not`); C++ names it by its index in the
  caller's piece list, at every level of the plan: a `Build` (the main model or one sub-assembly) holds the indices of
  its pieces in build order, and a function that works on a sub-list takes `members` (a span of indices) as Python takes
  the sub-list. `plan_build(bricks)` is `plan_build(bricks, every_piece(bricks), 0, "S")`.
- **`hanging_groups.cpp`:** the simulated build. `BuildSimulation` places the pieces layer by layer: a piece stands on the
  ground layer or on a piece that stands (the supports of a layer are the pieces of the layer below that touch its
  studs), the others hang and join the group of the hanging pieces under them (`HangingGroupTracker`: groups merge into
  the one with the lowest key, as the dict code does); a group joins on the layer where a standing piece rests on it.
  The order of everything that Python takes from a list, a dict or a sorted set is kept: groups by key, pieces by
  (layer, y, x) with a stable sort, joining pieces in the order of the layer's standing pieces.
- **`build_order.cpp`:** groups that share a joining piece are one unit (`merge_groups_sharing_joining_pieces`: the
  later group joins the unit with the lowest index and the other units are appended to it, which fixes the order of the
  unit's joining pieces); units are sorted by (join layer, lowest piece); every unit is a `SubAssembly` whose own build
  (ground = its lowest layer) is planned again, so a part that hangs inside a sub-assembly becomes "S1.1".
  `is_blocked_from_above` looks at the pieces built before (below the join layer, not in the unit and not in a unit that
  joins on the same layer or later). `floating` keeps the pieces with nothing under them that are in no sub-assembly.
- **`owned_layers.cpp`:** `allocate_owned_pieces` hands the owned pieces of the stock (`have`, `l_have`; nothing is
  changed) out in build order and answers by piece index (a `std::vector<bool>`); `ownership_by_layer` counts owned and
  to-buy pieces per layer and keeps the kinds to buy in the order Python's `Counter` lists them (`OrderedCounter`), so
  the caller says in which order the pieces come (all pieces in list order, or `pieces_placed_directly` in build order).
  `ToBuyKey` is a `std::variant<PieceKey, LKey>`; `l_key` (`stock_ledger.hpp`) is public now.
- **Done in P7.1:** `write_ownership_csv` (see "CSV writers (P7.1)").

Parity cases: `parity_data/build_order/` (`build_order_fixtures.py`, `build_order_scenes.py`, 21 cases, 467 lines, 67 kB).
Robot, frog and bear are named (the final model of the golden pack, counted against the public `stock.csv`), the nine
option sets of the P5 chain are named too (their output pieces in the `packing_chain` pack; `stock_file` where the chain
has one), nine scenes store their pieces and stock (a hanging plate, nested parts, two parts under one clamp, two units on
one layer, a floating plate, a blocked unit, neighbouring units, three parts under two clamps, L pieces against a
stock). The output is in columns of numbers, each on one line (names, heads, joining, pieces, steps, floating; owned,
layers, counts, kinds, complete); the kinds to buy and the layers of the pieces placed directly are stored for the golden
builds and the scenes only, because they follow from the pieces and the owned flags.

## CSV writers (P7.1)

`itb::instructions` (`cpp/src/instructions`) writes the CSV files of a build as text. Every function returns the whole
text and the caller writes it with `write_text_file`, which opens the file in binary mode, so no line end is changed on
any platform (Python opens its CSV files with `newline=""`).

- **`CsvText`** is Python's `csv.writer` in its default dialect: cells separated by commas, a cell quoted only when it
  holds a comma, a double quote or a line break (its quotes doubled), every row ended by CR LF, a row of one empty cell
  written as `""`, `add_empty_row` = `writerow([])` = a bare CR LF. The files of `tests/fixtures/public` are stored by
  Git with LF, so the parity test compares after CR LF is turned into LF and checks separately that the file it wrote
  has only CR LF line ends.
- **`inventory_csv_text`** (`export_inventory_csv`): rows by (section, long side, short side, height, colour id, L
  piece), the base before the figure (`base` < `figure`), `Brick` for height 3 else `Plate`, ` (special)` and the shape
  text `corner 2x2 (L, 3 studs)` for an L piece, a blank row, `TOTAL PIECES`.
- **`report_rows`**, **`stock_report_csv_text`**, **`buy_list_csv_text`** (`Stock.rows`, `Stock.write_report`): the
  ledger is counted from the final pieces with `itb::recount_stock` (`Stock.recount`: the owned pieces stay, the used
  ones are exactly the given pieces in their order), as `cli.write_stock_report` does. Rows are sorted by colour name,
  then tallest, largest footprint, longest and shortest side first. Python builds the rectangles first and the L pieces
  after them and sorts stably, so a rectangle comes before an L piece of the same size and colour; the C++ code does
  the same (no set order is involved, because two different rectangles never have the same sort key). Status:
  `not owned` (need and nothing owned), `short`, `ok`, `unused`.
- **`ownership_csv_text`** (`write_ownership_csv`): the name of a layer comes in as a function of the plate layer. The
  PDF's layer names are `layer_name` (P7.4, `layer_names.hpp`); the PDF (P7.5) passes it.

Tests: `CsvWritersFixture.*` (`csv_writers_fixture_test.cpp`) writes the inventory of robot, frog and bear and the stock
report and buy list of robot and frog from their committed model files and the public `stock.csv`; the unit tests use
one scene (`report_scene.hpp`) whose expected texts the Python package wrote. The two expected buy lists are new files
of `tests/fixtures/public` (the Android runner pushes every file of the folder that Python alone does not read); `tests/test_cpp_csv_writers_fixtures.py` checks that they are what Python writes.

## Test data

Tests find their files through two compile definitions (CMake cache paths): `ITB_TEST_DATA_DIR` (the public files of
the Python tests) and `ITB_PARITY_DATA_DIR` (the parity fixtures).

| Platform | The tests read | How the files get there |
|---|---|---|
| Windows, Linux, macOS | `tests/fixtures/public` and `cpp/tests/parity_data` of the checkout | already there |
| Android | `/data/local/tmp/itb_tests/data` and `.../itb_tests/parity_data` (set by the presets) | `run_android_tests.py` copies the files of `tests/fixtures/public` (not the Python-only ones) and the whole folder `parity_data` with `adb push` |
| iOS simulator | the folders of the checkout | nothing to copy: the simulator shares the Mac's file system |

A test that reads a new file of `tests/fixtures/public` needs no list entry: the runner pushes every file of the folder except `*.py`, `*.expected_environment.json` and
`*.expected_fingerprint.txt`.

## Model file

`itb::LegoModel` (`itb/core/model.hpp`) has the fields of the Python `LegoModel`: `grid` (`Grid3D<std::uint8_t>`,
[z, y, x]), `bricks` (`PlacedBrick`: x, y, z, w, d, `h_plates`, `colour`, `notch`), `base_layers`, `base_colour`,
`base_margin`, `accents` and `front`. `model_to_json_text` / `parse_model_json_text` (`itb/core/model_json.hpp`) write and
read it as JSON text; the keys are those of the Python fields (the colour is "color"), in alphabetical order, one space
of indentation, a final newline. The grid is a list of layers of rows of "0" and "1" characters; "grid_shape" is
[layers, rows, columns]; an accent is the list [z, y, x, text]; `format_version` is 1.

`cpp/tools/parity/model_json.py` writes the same bytes from a Python model and reads the file back into one;
`cpp/tools/parity/compare_builds.py MODEL.json --case robot --stock tests/fixtures/public/stock.csv` compares it with
`tests/fixtures/public/<case>.expected_*`: fingerprint and inventory CSV, and with `--stock` (the build's stock file)
the stock report counted from the final pieces, as `cli.write_stock_report` does (Gate P6). The example file
`tests/fixtures/public/model_json_example.json` pins the format: the Python test checks that the helper writes it, and
the C++ test reads it and writes it back byte for byte. After a change of the format, run
`python tests/test_cpp_model_json.py --update-example` and change the C++ side to match.

The final model of every golden case is also committed as a model file, `cpp/tests/parity_data/<case>/build_model.model.json`
(P1.4): `make_stage_fixtures.py` writes it with `model_json.py` from the recorded stage `build_model`, through the shared
helpers in `cpp/tools/parity/stage_model.py`. The C++ parity test `ModelFixture.EveryGoldenModelIsWrittenAsTheModelFilePythonWrote`
writes the same model with `model_to_json_text` and compares the two texts byte for byte (the file is read in binary
mode). Together with the real builds of P8.2 (`compare_builds.py --itb`), this keeps the claim of Gate P1 (C++ writes what Python writes, and Python
reads it back to the golden fingerprint) checked in CI on all five platforms. The files have LF line ends on every
OS (`.gitattributes`: `* text=auto eol=lf`).

The option `--save-model-json` of `itb` comes with the first step that builds a model (P8.1).

## Parity fixtures

`cpp/tools/parity/make_stage_fixtures.py` builds the public golden cases through the command line of the Python
package, with recording wrappers around the functions in its list `RECORDED_FUNCTIONS`, and writes
`cpp/tests/parity_data/<case>/` (committed). The build must give the golden fingerprint, so recording changes nothing.
No instructions are written.

Every folder of `parity_data` is one pack (FX1, 2026-12-23: 937 files became 46; `fixture_pack.py`): `cases.json` and
a few `arrays.<n>.bin`. The 12 GLB files of `mesh/`, the three `build_model.model.json` and `option_defaults.json` stay
single files.

| File | Contents |
|---|---|
| `cases.json` | `{"format": "itb-fixture-pack-1", "arrays": {name: {"file", "offset", "size"}}, "cases": {name: record}}`, cases and arrays sorted by name, one line per array; a record has `function`, `inputs` (every parameter, defaults included, before the call), `inputs_after` (only those the call changed in place), `output`; the case of a golden folder is the stage (`<function>`, `<function>_2` for a second call) |
| `arrays.<n>.bin` | the raw arrays (numpy, little-endian, C order) one after the other in the order of their names, each at a multiple of 8 bytes; a new file starts before one would pass 1 MiB. A record names an array by `{"array": name, "dtype", "shape"}`; the name is `<case>.<path>`, the former file name without `.bin` |
| `build_model.model.json` | the final model of the stage `build_model` as a model file (see "Model file"); not a pack file: a single file, compared byte for byte |
| `option_defaults.json` (in `parity_data`, next to the case folders) | the defaults of the build options (see "Build options"); written by `option_defaults.py` |
| `numeric/` (in `parity_data`, next to the case folders; one case per function) | seeded random arrays and what numpy / scipy computed from them, for the exact copies only, in the stage-file form (`inputs_after` is empty); written by `numeric_fixtures.py` (see "Numeric replicas") |
| `random/` (in `parity_data`, next to the case folders; one case per replica) | the first 10 000 draws of the random replicas and Python's `area ** 1.5`, in the stage-file form; written by `random_fixtures.py` (see "Numeric replicas", P2.4) |
| `voxel_grids/` (in `parity_data`, next to the case folders; one case per synthetic case) | seeded grids and small meshes and what `voxelize.py` makes of them (`_reconnect`, `downsample_voxels`, `voxelize_mesh`, `voxels_to_lego_units`, `surface_mask`; the JSON's `function` names it), in the stage-file form; written by `voxel_grid_fixtures.py` (P3.2b) |
| `shape_edits/` (in `parity_data`, next to the case folders; one case per synthetic case) | seeded grids and grids of blocks and what `shape_edits.py`, `drop_cells.py` and `ground_overhangs.py` make of them (the JSON's `function` names it), in the stage-file form; written by `shape_edit_fixtures.py` (P3.3) |
| `gap_fixes/` (in `parity_data`) | seeded grids, seeded thin sheets with gaps and grids of blocks, with seeded colours, and what `open_gaps`, `fill_pinholes`, `join_corners` and `fix_gaps_and_pinholes` make of them, in the stage-file form; written by `gap_fix_fixtures.py` (P4.3a) |
| `colour_cleanup/` (in `parity_data`) | text-layer scenes and seeded figures, and what the colour clean-up rules, the trim rings and the automatic clean-up of P4.3b make of them, in the stage-file form; written by `colour_cleanup_fixtures.py` (P4.3b) |
| `layer_packer/` (in `parity_data`) | seeded and built layers, layers below and small stocks, every layer of the golden robot, frog and bear, and what `pack_layer_staggered`, `brick_band` and `harmonize_bands` make of them, in the stage-file form (stocks and pieces as integer arrays, see "Layer packer (P5.1)"); written by `layer_packer_fixtures.py` from the golden packs (P5.1) |
| `packing_chain/` (in `parity_data`) | the cells, changed settings and stand of the 8 option sets of `run_diff.py` / `run_diff_extra.py` and the pieces and ledgers after `optimize_brick_placement` and the accents, in the stage-file form; written by `packing_chain_fixtures.py` (see "The packing chained (Gate P5)") |
| `colour_sampling/` (in `parity_data`, next to the case folders; one case per synthetic case) | triangles and points and trimesh's closest points, the barycentric weights of `colour_sampling.py`, and small meshes with sample points and their candidate triangles in the order of D3, in the stage-file form; written by `colour_sampling_fixtures.py` (see "Colour sampling") |
| `colour/` (in `parity_data`, next to the case folders; one case per conversion) | the sha256 of full tables of the OpenCV colour conversions and seeded samples, in the stage-file form: `rgb_to_lab`, `lab_to_rgb`, `rgb_to_lab_bytes`; written by `colour_fixtures.py` (see "Numeric replicas", P2.5) |

**Compact text (FX2, 2026-12-25; `cpp/tools/parity/compact_json.py`).** The cases of `cases.json` are written with
`compact_json_text`, not `json.dumps(indent=1)`: a list of numbers (a shape, a grid size, a colour list) is one line,
an object or list of lists that fits in 120 characters (a brick, an array entry `{"array", "dtype", "shape"}`) is one
line, anything longer has one member per line. The text parses to the same value, so the C++ reader, `--check`
(which compares parsed packs) and every tolerance are unchanged; only the line count fell (104 396 -> about 21 600
lines). Rules for every later phase: a fixture writer must go through `FixturePackWriter` (never write `cases.json`
with `json.dumps(indent=...)`); `tests/test_cpp_compact_json.py` fails when a committed `cases.json` is not exactly
what the writer writes (a hand edit or an old-style file). The three `build_model.model.json` stay as `model_json.py`
writes them (the C++ test compares their text). Generating fixtures at test time instead of committing them was
considered (user, 2026-12-25) and not done: the Android, iOS and MSVC jobs only run C++ against committed files, and
Python with trimesh does not run there; `make_stage_fixtures.py --check` is the bit-exact check of the committed packs.

An array equal to an earlier one of the same encoder (one case or one folder) is stored once, under the earlier name.
The JSON forms of dicts, slices, meshes and the stock are listed at the top of `cpp/tools/parity/stage_encoding.py`.
Folders of the recording computer are written as `{fixtures}` and `{outdir}`. No file may exceed 1 MiB (an array above
it, or a `cases.json` above it, is a `ValueError` of the writer; the fix is to split the folder).

After a change of the Python pipeline, of a golden case or of a pinned library, record again from the repo root
(`.venv` active) and commit the result:

```
python cpp/tools/parity/make_stage_fixtures.py
python cpp/tools/parity/make_stage_fixtures.py --check
```

`--check` compares a pack case by case and array by array (not file by file, so the layout of the blobs does not
matter): the same cases, the same records, every array byte for byte, except the float64 arrays of
`FLOAT64_TOLERANCE_BY_NAME_PREFIX` (`gaussian_filter.output.*` within 1e-12, D1; `trig_*` and `rotation_matrices.*`
within 1e-9, D2). Every other file is compared byte for byte, so a stale model file or a stale `option_defaults.json`
fails it like a stale stage. A difference is one line that names the pack, the case and the array, for example
`differs: numeric/cases.json: case gaussian_filter: array gaussian_filter.output.filtered.0`.

The C++ parity tests (program `itb_parity_tests`, `cpp/tests/parity/`) read them with `itb::parity::Fixture`
(`fixture.hpp`; `Fixture(folder, case_name)`, `Fixture::case_names(folder)`; the pack of a folder is parsed once, its
blob files are read once when first needed): scalars, lists and options as nlohmann/json values from `inputs()`, `inputs_after()` and `output()`;
arrays with `read_grid` (3 dimensions, `Grid3D<T>`), `read_vector`, `read_rows` (N x width) or `read_array` (any
shape). Element types: `std::uint8_t` (dtypes `uint8` and `bool`), `std::int32_t`, `std::int64_t`, `float` (`float32`, P2.5), `double`. A dtype, shape or
size that does not fit, an array that is not in the index or lies past the end of its blob, and a case that is not in
the pack are an `itb::Error` that starts with the path of `cases.json` and names the case (and the array).

## Build options

`itb/core/options.hpp` (header only) has every option group of `image_to_bricks/options.py` as a struct with the Python
names and defaults: `VoxelOptions`, `ColourOptions`, `ShapeOptions`, `PackingOptions`, `RepairOptions`, `BaseOptions`,
`OutputOptions`, collected in `BuildOptions`, plus the records they hold (`Box` of `CellRange`s, `AccentOption`, `Paint`,
`BaseZone`, `FrontOval`, `LayoutPiece`, `LayeredBaseOptions`). Floats are `double`, `None` is `std::optional`, a Python
dict is a vector of pairs in insertion order (`ColourAlias`). The Python `Accent` is `AccentOption`, because `itb::Accent`
is the placed accent of the model. Defaults that are not 0, 1 or false are named constants (`DEFAULT_...`). Functions
take `const BuildOptions&` or one group. `scale_boxes` (`--boxes-for-studs`) comes with P8.1.

Two tests keep the defaults equal (tolerance 0). `cpp/tools/parity/option_defaults.py` writes
`cpp/tests/parity_data/option_defaults.json`: `build_options` is `BuildOptions()` in the JSON form of the stage fixtures
(the same form as the `options` value of the stage `build_model`), `layered_base_options` is
`LayeredBaseOptions(hidden_layers=0)`, whose defaults `BuildOptions()` never reaches. `make_stage_fixtures.py` records the
file, so `--check` finds a stale one. The C++ test `OptionDefaults.EveryDefaultIsTheValuePythonHas` writes `BuildOptions{}`
in the same form (`tests/parity/options_json.*`, one field list for reading and writing) and counts the differing
values; the test `OptionsFixture.TheRobotOptionsAreTheDefaultsPlusTheCasesOwnSettings` reads the options of the stage
fixture `robot/build_model.json` and compares them with the defaults plus the settings of the case's command line
(written out in the test). A change of an option in Python: record the fixtures again, then change `options.hpp` and the
field list in `options_json.cpp`.

## Stock

`itb/core/stock.hpp` is the loading half of `image_to_bricks/stock.py` (`Stock.from_csv`): `load_stock_file(path)` and
`load_stock_text(text, source_name)` return a `StockLoading` with the `Stock` (`have`, `specials`, `l_have`) and `notes`,
the console lines Python prints while loading (the special pieces kept aside, the colours not in the palette); the
caller logs them. `Stock::used` and `stock_ledger.hpp` (P5.1) hold the ledger of used rectangular pieces and the queries
of the packers; `give`, the L-piece ledger and `recount` come with the steps that first need them (P5, P7.1); the report is in `itb::instructions`.

- The counts are `OrderedCounter<Key>` (`ordered_counter.hpp`): a counter that lists its keys in the order of first
  addition, as Python's `Counter` does (the notes and later the report depend on it). Like `counter[key] += 0`, adding 0
  lists the key.
- `PieceKey` is (height in plates, long side, short side, colour id) from `make_key`, which puts the long side first.
  `SpecialKey` adds the shape text; `LKey` is (height, colour) of the 2x2 "l, 3 studs" corner pieces among the specials.
- `csv_reader.hpp` (`read_csv_records`) reads CSV text with the rules of Python's `csv.reader` (excel dialect: quotes,
  doubled quotes, line ends LF / CR / CRLF inside and between records, a blank line is an empty record, text after a
  closing quote is kept). The loader then does what `csv.DictReader` does: the first record is the header, a blank
  record is skipped without counting, a missing cell is empty.
- The rules are those of `from_csv`, in the same order: a row without width_studs is skipped; a piece type that contains
  "special" goes to `specials` (an unknown colour: named in the notes as "<name> (special)"); an unknown colour (compared
  without letter case and spaces; the notes keep the spelling) is ignored and named; a missing height is 3 for the piece
  type "Brick" (any letter case, no surrounding spaces) and 1 otherwise, another height is an error that names the file
  and the line; the quantity is a decimal number cut towards zero and a rectangular row of 0 or less counts nothing.
  Line numbers count the records after the header (blank lines not counted), as Python's message does.
- Three things differ from Python, all on input no real stock file has: a size beyond 32 bits or a quantity of 9e18
  or more is an `itb::Error` (Python takes any integer); digit separators ("1_0") are an error (Python takes them);
  only ASCII spaces are trimmed around a cell, so a number with a no-break space is an error and a colour name with one
  is "not in the palette" (Python trims every Unicode space). A cell that Python rejects is an error here too.

Tests: `StockLoading.*`, `CsvReader.*`, `OrderedCounter.*` (unit, one test per rule, expected values from the Python
code) and `StockFixture.*` (parity). `StockFixture.TheStockLoadedFromStockCsvIsTheStockPythonLoadedInEveryCase` loads
`tests/fixtures/public/stock.csv` and compares all five ledgers, key by key and in order, with the `output` of
`<case>/load_stock.json` (robot and frog; bear ran without a stock): metric
`PARITY|P2 stock|<case>|owned pieces of stock.csv|rows differing|0|0`. A second test compares the notes with the line
Python prints for that file (`lines differing`). The test data file `stock.csv` goes to the device with the Android
runner. The fixture does not exercise swapped sides or letter case of colours (its rows are already long side first and
spelled as in the palette): the unit tests do.

## Numeric replicas

`itb::numeric` replaces the numpy / scipy calls of the Python package, with the parameters the package uses (found by
searching `image_to_bricks`, without `images_to_model`), not the whole libraries. Results are identical (E0); floats
bit for bit. Two kinds (PLAN.md 5.1, standard library first):

- **Helpers** with integer results, which any correct implementation gives: plain code on top of `std` (`std::map`,
  `<numeric>`), no copy of numpy's or scipy's internals, proven by unit tests (no parity fixtures). `floor_div` /
  `floor_mod`, `count_values` / `bincount`, `convolve` (P2.3a); dilation / erosion and `binary_fill_holes` (P2.3b).
- **Exact copies** of the library's algorithm, where a float result or an order depends on it: `pairwise_sum` (P2.3a;
  used for the centre of mass in `stability`, whose z values (i + 0.5) * 3.2 are not exact in binary), the region
  numbers of `label` (P2.3b), the tie choice of the EDT indices (P2.3c), `gaussian_filter` (P2.3d; identical except its
  weights' `exp`, DEVIATIONS.md D1). Each gets unit tests and a parity fixture of seeded random arrays.

P2.3a:

| C++ | Python | Notes |
|---|---|---|
| `floor_div`, `floor_mod` (`integer_division.hpp`) | `//`, `%` of integers | rounded towards minus infinity; division by 0 and the smallest int64 // -1 are an `itb::Error` |
| `pairwise_sum` (`pairwise_sum.hpp`) | `np.sum` of a whole float64 array | numpy 2.2's order: identity 0.0, then chunk by chunk of 8192 values (its buffer size) the pairwise sum of the chunk (runs under 8 added in order from -0.0, blocks of up to 128 with 8 partial sums, longer runs split after a multiple of 8 of their half), as a loop instead of numpy's recursion; all -0.0 sums to 0.0. numpy 2.5 has no 8192 chunks: a numpy upgrade must re-record the fixture and adapt this |
| `count_values`, `bincount` (`unique.hpp`, templates) | `np.unique(..., return_counts=True)`, `np.bincount(..., minlength=)` | `count_values` returns a `std::map` (keys ascending = numpy's unique values; for `np.unique` alone take the keys or use `std::set`); any integer type (labels, colour ids, masks as `std::uint8_t`); counts are int64; a negative value in `bincount` is an `itb::Error` |
| `convolve` (`convolve.hpp`) | `ndimage.convolve(int32, int32 weights, mode="constant", cval=0)` | 3D; a 2D call is a grid of one layer; the kernel is a list of (weight, offset) taps; weights with an even size are rejected (the package uses 3 x 3 and 3 x 3 x 3); summed in double (no int64 overflow; exact for the counts), a result beyond int32 is an `itb::Error` |

P2.3b (masks are `Grid3D<std::uint8_t>`, non-zero = in the mask; a 2D call is a grid of one layer with a structure of
one layer, which also keeps a 3D call within each layer):

| C++ | Python | Notes |
|---|---|---|
| `Structure`, `cross_structure_2d`, `square_structure_2d`, `face_structure_3d`, `cube_structure_3d`, `offset_cell` (`structure.hpp`) | `generate_binary_structure(2, 1)`, `np.ones((3, 3))`, `generate_binary_structure(3, 1)`, `np.ones((3, 3, 3))`; the package's `_CROSS`, `_IN_LAYER`, the (1, 3, 3) cross, `face` | a structure has odd sizes and cells symmetric about the centre (scipy's label rejects others; every structure of the package is symmetric, so scipy's mirroring in dilation changes nothing); `offsets()` lists the set cells from the centre in C order |
| `label` (`label.hpp`) | `ndimage.label(mask, structure)` | exact copy of the numbering: scipy numbers the regions in the order of their first cell in C order; C++ scans in C order and floods each new region (a list of cells to visit, no recursion). Default structure = `cross_structure_2d()` / `face_structure_3d()`. int32 labels and count |
| `binary_dilation`, `binary_erosion`, `binary_fill_holes` (`morphology.hpp`) | `ndimage.binary_dilation(mask, structure)` (iterations 1), `ndimage.binary_erosion(mask, structure, iterations, border_value=0)`, `ndimage.binary_fill_holes(mask)` (2D, and 3D through trimesh `VoxelGrid.fill()`) | helpers: any cell / every cell at a structure offset in the mask (outside the grid = not in the mask); erosion repeated `iterations` (>= 1) times; fill = mask plus every region of the cells outside the mask (`label` with the structure) that has no neighbour outside the grid |

P2.3c:

| C++ | Python | Notes |
|---|---|---|
| `distance_transform_edt_indices` (`distance_transform.hpp`) | `ndimage.distance_transform_edt(mask, return_indices=True)` (3D, no `sampling`; the package drops the distances) | exact copy of scipy 1.18.1 `_ComputeFT` / `_VoronoiFT` (`ni_morphology.c`): for every cell the nearest cell outside the mask (value 0), as a `Grid3D<GridIndex>` (`[z, y, x]` of the result = `indices[:, z, y, x]`). scipy's recursion over the axes is one pass along z, then y, then x over every line (a line reads and writes only its own cells), so C++ loops; the candidate test and the walk keep scipy's float expressions and tie rules (on a tie the earlier candidate stays; across axes that is not the first cell in C order). Distances are not computed. A mask without a cell outside it is an `itb::Error` (scipy returns -1 there; the package never calls it so). Exact while every axis has fewer than 2^17 cells |

P2.3d (not called by the package; the user's decision 2026-12-06):

| C++ | Python | Notes |
|---|---|---|
| `gaussian_filter`, `gaussian_radius`, `gaussian_kernel`, `GaussianFilterOptions`, `BoundaryMode` (`gaussian_filter.hpp`) | `ndimage.gaussian_filter(input, sigma, mode=, cval=, truncate=, radius=)` of float64 arrays, order 0 | port of scipy 1.18.1 `_gaussian_kernel1d` (`exp(-0.5 / sigma^2 * x^2)`, divided by its `pairwise_sum`), `gaussian_filter1d` (radius `int(truncate * sigma + 0.5)` unless given), `gaussian_filter` (one `correlate1d` pass along z, y, x, each on the result before; an axis with sigma <= 1e-15 is skipped), the symmetric branch of `NI_Correlate1D` (centre * w[0], then (left + right) * w[-d] from the outermost pair inwards) and `NI_ExtendLine` (reflect, mirror (one cell: nearest), wrap, nearest, constant; scipy's grid-* names are the same code). One sigma per axis, one mode, cval, truncate and radius for all axes; a 2D call is a grid of one layer with sigma 0 along z (the same bits as scipy's 2D call). Not ported: other orders, `output=`, `axes=`, a mode or radius per axis. A negative or NaN sigma or truncate, or a radius beyond int32, is an `itb::Error`. **Not bit-identical (D1):** the weights use `std::exp`, whose last bit differs between platforms and from numpy's `exp`; everything after the `exp` is (fuzz against scipy run with the same `exp`: 0 differences). The error is about 5e-15 of the largest input |

P2.4 (random numbers; `include/itb/numeric/random/`, `src/numeric/random/`, PLAN.md 4.5). Both Python generators are
MT19937, and `std::mt19937` is MT19937 bit for bit (the C++ standard fixes its output), so it is the engine of both
replicas. Only what `std` does differently is our own code. No standard distribution, no `std::rand`, no
`std::seed_seq` (the source rules forbid the first two).

| C++ | Python | Notes |
|---|---|---|
| `random_double_53bit` (`random/random_double.hpp`) | numpy 2.2.6 `mt19937_next_double`, CPython 3.12 `random_random` (genrand_res53) | `(a * 2^26 + b) / 2^53` with a = next output >> 5, b = the output after it >> 6; every step exact, so the same on every platform |
| `LegacyRandomState`, `UniformBounds` (`random/legacy_random_state.hpp`) | `np.random.RandomState(seed).uniform(low, high, count)` (`base/stand.py`: `uniform(0, 2 * np.pi, 4)` per base zone) | numpy's integer seeding (`mt19937_seed`) is init_genrand, which is exactly the constructor `std::mt19937(seed)`: no own seeding code. Seed `std::uint32_t` (numpy accepts 0 .. 2^32 - 1). `low + (high - low) * x` per draw, `high - low` computed once (numpy's scalar path); calls go on from each other; a range that is not finite is an `itb::Error` (numpy: OverflowError) |
| `PythonRandom` (`random/python_random.hpp`) | `random.Random(seed)`, `random()`, `choices(population, weights=)[0]` (`packing/joint_retile.py`, seed 7) | CPython seeds with `init_by_array` of the 32-bit words of abs(seed) (low word first); C++ computes that state and hands it to `std::mt19937::seed` through a seed sequence whose `generate` copies the 624 words (`result_type` keeps the name the standard demands: `NOLINT`, PLAN.md 5.6). The constructor takes abs(seed) as `std::uint64_t`. `choices` returns the index: cumulative weights with `std::partial_sum` (left to right, like `itertools.accumulate`), `total = last + 0.0`, then `std::upper_bound` (= `bisect_right`) of `random() * total` over all but the last cumulative weight (CPython's `hi = n - 1`; no real draw reaches that limit, so no test sees it). Exactly one `random()` per call, also for one weight. No weights, a total of at most 0 or not finite: `itb::Error`, nothing drawn |
| `power_three_halves` (`power_three_halves.hpp`) | `area ** SIZE_WEIGHT_POWER` (1.5) of joint_retile, areas 1 .. 30 (`RETILE_MAX_CELLS`) | Python calls the platform's `pow`, which no standard requires to be correctly rounded; C++ computes `std::sqrt(area^3)` (area^3 is an exact double up to 208063, IEEE `sqrt` is correctly rounded), the correctly rounded value. Equal to Python wherever `pow` is correctly rounded: glibc for 1 .. 1334 (its first miss is 1335; 157 misses in 1 .. 200 000, checked 2026-12-08); `tests/test_cpp_random_fixtures.py` checks 1 .. 30 on every platform of the Python CI |

`random/<replica>.json` (P2.4, `cpp/tools/parity/random_fixtures.py`; every draw is exact, so the files are the same on
every platform; ~460 KB in 29 files):

- `legacy_random_state.json`: streams of `uniform` calls (`seed`, `calls` with `low`, `high`, `draw_count`), output
  `draws` (float64, all calls of a stream in order). Seed 1 (the package's default) as stand.py draws it (3 zones of 4
  phases) and then up to 10 000 draws, seed 2^32 - 1 with 10 000, seeds 0, 7, 2^31 with 100, seed 12345 with a low of
  -3.5 and a high below low.
- `python_random.json`: inputs `all_weights` (64 weight lists of 1 .. 20 entries, area ** 1.5 of areas 1 .. 30, one after
  the other) with `weight_list_sizes`, and `streams` (`seed`, which CPython uses as abs(seed), `random_count`,
  `weight_list_indices` int32); output per stream `randoms` (float64) and `chosen` (int32). Each stream draws
  `random_count` random() first, then one `choices` per index. Seeds 7 and 2^40 + 3 with 10 000 of each, 0, -7,
  2^32 - 1, 2^32, 2^64 - 1 with 100.
- `power_three_halves.json`: `values` 1 .. 30 (int64), `powers` = Python's `value ** 1.5` (float64).

Metrics (`RandomFixture.*`, `random_fixture_test.cpp`), all with tolerance 0: `PARITY|P2 random|-|numpy
RandomState(seed).uniform, 6 seeds ...|draws differing|0|0`, the same for `CPython Random(seed).random` and `choices`,
and `area ** 1.5 ...|values not bit-identical|0|0`. Planted defects fail them or the unit tests: init_by_array without
`+ j` (10 200 and 7591 draws differing), a shift of 6 instead of 5 (20 500), `a * sqrt(a)` instead of `sqrt(a^3)` (8 of
30 values), `lower_bound` instead of `upper_bound` (unit test; a tie never happens with real draws).

`itb::unravel_index` (`grid.hpp`) gives the cell of a place in C order, `itb::ravel_index` the place of a cell.

Parity (exact copies only): `cpp/tools/parity/numeric_fixtures.py` writes the cases `<function>` of `cpp/tests/parity_data/numeric/cases.json`
(P2.3a: `pairwise_sum`) from `np.random.RandomState(20261206)` (one stream per file; numpy keeps that stream unchanged
between versions), with the outputs of the pinned numpy. The inputs are made from integer draws and exact float
operations only (`np.ldexp` of 53-bit integer mantissas, exponents -80 to 80): `standard_normal` and `np.power` use the
platform's log / exp and gave other bits on Windows than on Linux in the first version. The values span many binary
orders of magnitude, so the order of the additions shows; their lengths sit around 8 / 128 / the splits, plus runs of
-0.0. `make_stage_fixtures.py` writes the folder,
so `--check` finds it stale; `tests/test_cpp_numeric_fixtures.py` checks the committed files and recomputes the sums.
The C++ test `NumericFixture.*` (`numeric_fixture_test.cpp`) prints
`PARITY|P2 numeric|-|pairwise_sum of seeded float64 arrays|sums not bit-identical|0|0`.

`label.json` (P2.3b, scipy 1.18.1): 6 masks for each call the package makes (default, cross and ones in 2D; default, face
and ones in 3D), drawn as integers (shape, density 5-85 %, cells), 2D up to 32 x 32, 3D up to 12 x 12 x 12; inputs
`calls` (`structure` name, `mask` bool), output `regions` (`labels` int32, `region_count`). 2D arrays are read as grids of
one layer. Metric: `PARITY|P2 numeric|-|label of seeded random masks (2D and 3D, every structure the package
passes)|elements differing|0|0` (cells with another region number, plus 1 per differing region count).

`distance_transform_edt.json` (P2.3c, scipy 1.18.1): 36 3D masks drawn as integers, made for ties: 12 small (axes up to
5 cells), 12 up to 12 cells per axis, 12 drawn up to 6 cells per axis and mirrored along every axis (sharing the middle
plane or not); 5-97 % of the cells in the mask, at least one outside it. About half of the mask cells have two or more
equally near cells. Inputs `masks` (bool), output `indices` (int32, shape (3, z, y, x)). Metric: `PARITY|P2 numeric|-|
distance_transform_edt indices of seeded random and mirrored 3D masks (many ties)|elements differing|0|0` (elements of
the indices arrays; all of them when the sizes differ).

`gaussian_filter.json` (P2.3d, scipy 1.18.1, recorded on the Windows PC with numpy 2.2.6): 30 calls (3 per mode and rank,
2D up to 24 x 24, 3D up to 8^3) and 3 edge cases (sigma at and just above 1e-15, a 1 x 3 x 1 line with mirror (single-cell lines along z and x; not one cell, whose output may
equal its input bit for bit on one platform only, and the encoder then stores it once), radius 30 on a
2 x 3 array with wrap); values below 64 (integer draws times 2^-24); sigma per axis 0, k / 8 (radius 0 to 80, longer than
the arrays) or k * 2^-18; truncate 4, 1.5 or 2.75; radius given in a third of the calls. Inputs `calls` (`values`
float64, `sigmas`, `mode`, `cval`, `truncate`, `radius` or null), output `filtered` (float64). Metrics (D1):
`PARITY|P2 numeric|-|gaussian_filter of seeded float64 arrays (2D and 3D, every mode)|max abs error|<value>|1e-12` and the
same with `elements not bit-identical|<count>|info`. A NaN difference (one side NaN) and a call with another number of
elements make the error `inf`, so the metric fails (Gate P2: `std::max` alone skipped a NaN). The outputs come from numpy's `exp`, which differs between platforms (the CI runner's
Linux numpy against the PC's): `--check` (`fixture_compare.py`, `FLOAT64_TOLERANCE_BY_NAME_PREFIX`) compares
the arrays `gaussian_filter.output.*` of `numeric/cases.json` value by value within 1e-12 and everything else byte for byte (the user's choice,
2026-12-08); `test_cpp_numeric_fixtures.py` compares them with scipy within 1e-12 too. The tolerance does not see a change in the order of the additions
(about 1e-15); the throw-away fuzz did (0 differences against scipy with the same `exp`).

Colour conversions (P2.5a, OpenCV 5.1.0 = opencv-python 5.1.0.95, sources read from a sparse clone of the tag):
`OpenCvLabConverter` (`colour/opencv_lab.hpp`) builds OpenCV's tables once in its constructor; `rgb_to_lab(RgbFloat)`
is `cv2.cvtColor(pixel, cv2.COLOR_RGB2LAB)` of a float32 pixel. The package calls OpenCV with images one pixel wide
(`palette_matching.rgb_to_lab`: `reshape(-1, 1, 3)`), so OpenCV runs its scalar loop for every pixel; that loop is the
port (OpenCV's SIMD loop gives other bits for Lab->RGB). Float RGB->Lab with sRGB is OpenCV's fixed-point path: each
channel clipped to 0 .. 1 and rounded to a multiple of 2^-14 (`std::lrint`, half to even), then L, a, b interpolated in
the 33^3 int16 table (`build_rgb_to_lab_table`, blue as the first axis as in OpenCV, 8 corners per point) with weights
in steps of 1/16, then `L * 100`, `a * 256 - 128`. OpenCV builds the table with its own softfloat: + - * / are IEEE
operations (`float` / `double`), `mulAdd` is `std::fma`, `cvRound` is `std::lrint`; its `cbrt` (Turkowski's rational
polynomial, mantissa cut, not rounded) and `pow` (its own `exp` / `log` with their tables) are `opencv_cube_root` and
`opencv_power` (`colour/opencv_soft_math.hpp`, domain: what the tables need; outside it an `itb::Error`). So the tables
and every pixel are the same on every platform (E0, no deviation), given no contraction (`ItbFloatingPoint.cmake`).

Parity: `colour_fixtures.py` writes the case `rgb_to_lab` of `cpp/tests/parity_data/colour/cases.json` through the package's own
`rgb_to_lab`, each value divided by 255 in float32: the sha256 of L, a, b (little-endian float32) of the full table of
whole values 0 .. 255 per channel (2^24 colours, red slowest, blue fastest: surface, palette and single-cell colours)
and of 1 000 000 half-step colours 0, 0.5, .. 255 (the medians of `cluster_to_lego`) drawn as
`floor(RandomState(seed).uniform(0, 511, 3 * count)) / 2`, which the C++ test draws with `LegacyRandomState`; and 4096
seeded region means (float32 sum / cell count, `map_regions_to_lego`) with their Lab values. The full half-step table
(511^3) took 10 min in an MSVC Debug build, so it became samples (user, 2026-12-12). The C++ test `ColourFixture.*`
(`colour_fixture_test.cpp`) hashes the same bytes with picosha2: `PARITY|P2 colour|-|RGB->Lab float of all 256^3 whole
colours (0 .. 255 / 255), as sha256|tables differing|0|0`, `... of 1 000 000 seeded half-step colours ...|sample sets
differing|0|0` and `... of 4096 seeded region means ...|elements not bit-identical|0|0`. The whole-colour test also prints
its hash (`C++ sha256 of the RGB->Lab table: ...`), the hex string `colour_fixtures.py` records (reel R3). About 2 s in Release and 18 s
in a gcc Debug build. `tests/test_cpp_colour_fixtures.py` also hashes `cv2.cvtColor` of the 2^24 colours and of the
drawn half steps directly. Expected values of the
unit tests come from OpenCV's own `softfloat.cpp`, built alone (no OpenCV library).

Float Lab->RGB (P2.5b): `OpenCvLabConverter::lab_to_rgb(LabFloat)` is `cv2.cvtColor(pixel, cv2.COLOR_LAB2RGB)` of a
float32 pixel as `palette_matching.enhance_colors` calls it (one pixel per row, so OpenCV's scalar `Lab2RGBfloat` loop;
the SIMD loop gives other bits on 9 265 916 of the 2^24 boosted colours). In float with OpenCV's literals: L <= 8 gives
Y = L / 903.3 and f(Y) = 7.787 Y + 16/116, else f(Y) = (L + 16) / 116 and Y = f^3; f(X) = a / 500 + f(Y),
f(Z) = f(Y) - b / 200, each cubed above 6/29 and (f - 16/116) / 7.787 below; then OpenCV's XYZ->sRGB matrix with each
column times the D65 white, rounded to float, added X, Y, Z in that order; each channel clipped to 0 .. 1 (NaN gives
1) and gamma-encoded by OpenCV's spline (`build_linear_to_srgb_spline`: `applyInvGamma`, `opencv_linear_to_srgb`, in
double with `opencv_power(x, 1 / 2.4)`, at the 1025 knots 0, 1/1024, .., 1; `splineBuild` solved in float in OpenCV's
order, `build_cubic_spline`) at `linear * 1024` (`interpolate_cubic_spline`: segment of the integer part,
`((d t + c) t + b) t + a`). Any finite L, a, b works (out-of-gamut colours clip). Around the call, `enhance_colors`
also lifts L with numpy's float32 `** 0.85` (P4.2), multiplies a and b by float32(1.3), and turns the result into uint8
with `* 255 + 0.5`, clip and truncation (P4).

uint8 RGB->Lab (P2.5b, `colour/opencv_lab_bytes.hpp`): `OpenCvByteLabConverter::rgb_to_lab(RgbByte)` is OpenCV's
`RGB2Lab_b` as `surface_cleanup.denoise_voxel_colors` calls it (reached only through `USE_DENOISE = False`, ported as
agreed). Integers only: linear light from `build_srgb_to_linear_byte_table` (`sRGBGammaTab_b`, 256 entries
`round(2040 * applyGamma(v / 255))`), X, Y, Z / white with the coefficients `round(4096 * matrix / white)`
(`build_rgb_to_xyz_byte_coefficients`: 1777, 1541, 778 / 871, 2929, 296 / 73, 448, 3575) and `CV_DESCALE(.., 12)`,
their f from `build_lab_cube_root_byte_table` (`LabCbrtTab_b`, 3072 entries `round(2^15 * f(i / 2040))`), then
`L = CV_DESCALE(296 f(Y) - 1336934, 15)`, `a = CV_DESCALE(500 (f(X) - f(Y)) + 128 * 2^15, 15)`, `b` with 200 and
f(Y) - f(Z), each saturated to 0 .. 255. `CV_DESCALE` is an arithmetic shift, written as `floor_div` (a and b can be
negative before it in principle; clang-tidy 23 refuses `>>` of a signed value). OpenCV's SIMD loops do the same integer
operations, so the result does not depend on the image shape (checked on all 2^24 colours). After the call the package
computes float32 `np.hypot(a - 128, b - 128)` (the platform's `hypotf`: P4).

Parity (P2.5b): `colour_fixtures.py` writes `colour/lab_to_rgb.json` (sha256 of R, G, B as little-endian float32 of
the Lab of all 2^24 whole colours with a and b times `SAT_BOOST` in float32, L left as it is because of the `** 0.85`;
sha256 of 1 000 000 Lab colours drawn with `RandomState(20261214).uniform`, all L in -20 .. 120, then all a, then all b
in -200 .. 200, as float32, drawn again in C++ with `LegacyRandomState`; 360 edge colours, every combination of L in
{-1, 0, 1e-6, 8 - 1 ulp, 8, 8 + 1 ulp, 50, about 100 - 1e-5, 100, about 100 + 1e-5} and a, b in {-500, -128, 0, 60, 127, 500},
stored with their RGB) and `colour/rgb_to_lab_bytes.json` (sha256 of the uint8 L, a, b of all 2^24 colours). Both call
`cv2.cvtColor` through helpers with the package's shape, dtype and code (`package_lab_to_rgb`,
`package_rgb_to_lab_bytes`); `test_cpp_colour_fixtures.py` checks with `mock.patch.object(cv2, "cvtColor", wraps=...)`
that `enhance_colors` and `denoise_voxel_colors` still call OpenCV that way. C++ metrics (tolerance 0): `Lab->RGB float of
the Lab of all 256^3 whole colours with a, b x 1.3 (float32), as sha256|tables differing`, `Lab->RGB float of
1 000 000 seeded Lab colours ...|sample sets differing`, `Lab->RGB float of 360 edge colours ...|elements not
bit-identical`, `RGB->Lab uint8 of all 256^3 colours, as sha256|tables differing`. All seven colour tests: about 5 s in
Release, 55 s in a gcc Debug build (cloud, 2026-12-13). Only the edge grid sees a change of the `L <= 8` test to
`L < 8`; only the full uint8 table sees one cube-root entry off by one (planted defects).

## Parity metrics

A parity test prints every metric as one line of its output (`cpp/tests/parity/metric.hpp`, `print_metric_line`):

```
PARITY|<phase>|<case>|<what>|<metric>|<value>|<tolerance>
```

Seven fields separated by `|`; the text fields hold no `|` or line end. `phase` is the phase of PLAN.md 4.2.1 (`P2 options`),
`case` the golden case or `-`, `what` what is compared, `metric` what is counted or measured (`values differing`). `value`
and `tolerance` are numbers in the shortest exact form (`0`, `2.5e-10`); the metric is within its tolerance when the value
is at most the tolerance. A tolerance of `info` is reported only. Example:
`PARITY|P2 options|robot|options of build_model|values differing|0|0`.

ctest keeps the output of every test in `<build folder>/Testing/Temporary/LastTest.log`. After the tests ran:

```
python cpp/tools/parity/report.py cpp/build/<preset>
```

writes the table `cpp/build/<preset>/parity_report.md` (phase, case, what, metric, value, tolerance, result `ok` / `FAIL` /
`info`, and the totals) for the gate messages. `--log FILE` reads another log, such as the saved output of the Android or iOS test runner (CI does that). Exit code 0:
every metric within its tolerance; 1: one outside; 2: no log, no metric line or a malformed line. The tests of the format
are `ParityMetric.*` (C++, `metric_test.cpp`) and `tests/test_cpp_parity_report.py`; both use the same sample line.
`count_not_bit_identical` (`metric.hpp`) counts the float64 positions whose bits differ, for the metrics "... not
bit-identical" and "draws differing" (P2.4 moved it there from `numeric_fixture_test.cpp`).

In CI (since Gate P2) every job that runs the tests writes this table into its job summary: the desktop jobs after
each `ctest` run (Release only since CI1; `ctest` itself shows the output of failed tests only), the Android and iOS jobs
from the saved output of their runner (`--log`). A run without any metric line fails that step. Since P8.2 the desktop jobs pass
`--require cpp/tools/parity/required_metrics.txt`: the list of (phase, case, what, metric) with how many lines of each a
run must print, so a test that is filtered out or stops before its metric line fails the step ("Missing metrics" in
the report). After a step adds or removes metric lines, write the list again from a full run:
`python cpp/tools/parity/report.py cpp/build/linux-gcc --write-required cpp/tools/parity/required_metrics.txt`.

## Build comparison and log comparison (P8.2)

`python cpp/tools/parity/compare_builds.py --itb cpp/build/linux-gcc/apps/itb/itb --workdir NEW_FOLDER [--only CASE]`
builds every case of `build_cases.py` (the 4 golden cases of `tests/fixtures/public/golden_cases.json` and the 9 option
sets of `packing_chain_fixtures.OPTION_SETS`, the hand-built layout written into the work folder) with
`model_to_bricks.py --save-model` and with `itb --save-model-json`, into `<workdir>/<case>/python` and `.../cpp`, in
parallel. It compares (`build_outputs.py`, `log_compare.py`) and prints one line `PARITY|P8|<case>|<what>|...|0` each:

| What | How |
|---|---|
| pieces | fingerprint of the Python pickle against the one of the model file (E0) |
| CSV files | every `*.csv` of both folders, bytes after LF normalising (E0): inventory, stock report, buy list, owned layers, stability |
| logs | `run_log.txt` line for line after the exceptions below (E0) |
| pictures | the same picture files on both sides (E2: pixels are reviewed with `side_by_side.py`) |
| PDF | page count and text of every page (pypdfium2) (E2) |

**Log exceptions** (the only lines that may differ): the first line (the command); tqdm's "Colouring voxels" bar;
"  saved colour debug: ..." (colour debug pictures, not ported); the six lines of `--debug`'s "Brick placement
verification" (not ported); the time of a tie repair phase ("done in N s"); the output folder and the model file's
extension (`.pkl` / `.json`). Everything else, warnings and the stock note included, is equal.

**Canonical fingerprint.** `FullBuildFixture` builds robot, frog and bear and compares the sha256 (picosha2) of the
sorted piece lines `x y z w d h colour notch` with `cpp/tests/parity_data/golden/<case>.fingerprint.txt` on every
platform (metric phase "P8 fingerprint"). `cpp/tools/parity/canonical_fingerprint.py` writes the files from the
golden pickles (`--check` in CI).

## Benchmark (P8.3)

`python cpp/tools/parity/benchmark.py --itb cpp/build/linux-gcc/apps/itb/itb --workdir NEW_FOLDER [--runs 5] [--only
CASE]` builds robot, frog, bear and `bear_16_studs` (the bear's arguments with `--target-studs 16`, for the mobile
memory budget; made from the arguments, no fixture) with `model_to_bricks.py` and with `itb`, the two sides taking
turns, each run into `<workdir>/run_<n>/<case>/<side>` with the arguments of `build_cases.py`. Per case and side: the
median wall-clock time (with process start) and the highest peak resident memory of the runs. `process_measure.py`
measures a run without an extra package: on Linux and macOS the child's maximum resident set (`os.wait4`), on Windows
the peak committed memory of the largest process of the child's tree (a job object through ctypes: the child starts
suspended and joins the job first, because a venv's `python.exe` is a launcher that starts the real interpreter).
It prints info-only metric lines `PARITY|P8|<case>|speed|...` and `...|memory|...` (`report.py --log` collects them)
and a Markdown table; it fails (exit code 2) only when a build fails. Not run in CI: runner times are noisy and the
numbers are information (PLAN.md 4.2.1: speed-up target >= 5x on the bear, mobile budget <= 500 MB at 16 studs).

## Data flow

One build, from the model to the files (the steps of `optimize_brick_placement` and `write_outputs`):

1. **mesh**: load the GLB, rotate, scale, voxelise (supersampling, thin parts, hollowing), shape edits.
2. **colours**: sample the surface colours, match them to the LEGO palette, clean up the colour regions.
3. **packing**: pack every layer into bricks and plates, repair loose or weak joints, anchor floating pieces, merge
   plates, swap in L pieces, add accents.
4. **base**: the stand (`--base`), packed with the same ledger.
5. **analysis**: contact graph, stability check, build order, owned layers.
6. **instructions**: inventory, stock report and buy list as CSV, layer maps and step pictures, the instruction PDF.

`numeric` (replicas of numpy, scipy, OpenCV and CPython calls) and `core` (options, palette, grid, model, stock) sit
under every step. The same function `itb::pipeline::run_build` serves the `itb` command and the C API.

## Parity levels

Every stage was recorded from the Python reference and compared in a test (levels in PLAN.md 4.2):

| Level | Meaning | Where it applies |
|---|---|---|
| E0 | identical | cells, colours, piece lists, CSV text, fingerprints, counts; the default |
| E1 | identical when printed | floats that reach the output only as log text |
| E2 | same content, not same pixels | PNG pictures and the PDF (structure dump, page text) |
| Deviation | not identical, with the user's yes | `DEVIATIONS.md`: D1 `gaussian_filter` weights (1e-12), D2 `sin` / `cos` of a rotation (1e-9 mm), D3 equal distances in the k-d tree, D4 CIEDE2000 (1e-5) |

Three checks keep it that way on every platform: stage fixtures (`cpp/tests/parity_data`), golden builds (robot, frog,
bear, textured robot), and the canonical fingerprint of the golden builds on all five platforms. `report.py` collects
the metrics (see "Parity metrics").

## Build

- `itb_add_module` (`cpp/cmake/ItbModule.cmake`) creates every library module with the warnings of PLAN.md 5.2 as
  errors and the floating-point rules of 4.4.
- `itb_add_test` (`cpp/tests/CMakeLists.txt`) creates a GoogleTest program with assertions on (`NDEBUG` removed from the flags of
  `cpp/tests/` only).
- `itb_enable_static_analysis` (`cpp/cmake/ItbStaticAnalysis.cmake`) runs clang-tidy on the same targets when the
  preset `linux-tidy` switches it on.
- Third-party code lives in `cpp/third_party` (git submodules) and is added as `SYSTEM`.
- `itb_apply_target_rules` (`cpp/cmake/ItbModule.cmake`) gives modules and tests the same rules, including the
  sanitizers (`ItbSanitizers.cmake`) and the coverage instrumentation (`ItbCoverage.cmake`) a preset switches on.
- Presets (`cpp/CMakePresets.json`): `windows-msvc`, `linux-gcc`, `linux-clang`, `macos`, each also as `-debug`;
  the Linux checks `linux-tidy`, `linux-sanitize` and `linux-coverage`; `android-arm64` and `android-x86_64`;
  `ios-device` and `ios-simulator`. Build trees: `cpp/build/<preset>/`, test programs in
  `cpp/build/<preset>/test_programs/`; the multi-config generators put them one folder deeper, per configuration
  (`windows-msvc`: `test_programs/Release/` and `test_programs/Debug/`; iOS: `test_programs/Release/`).

First checkout: `git submodule update --init --recursive` (nlohmann/json is marked `shallow`: its history is large). Then, in `cpp/`:

```
cmake --preset linux-gcc
cmake --build --preset linux-gcc
ctest --preset linux-gcc
```

## CI

`.github/workflows/cpp_ci.yml` runs on every pull request, and on pushes to `main` that change `cpp/`,
`docs/cpp_port/`, the Python
pipeline and its public fixtures, `requirements.txt`, `.gitmodules`, `.pre-commit-config.yaml`, a `cpp_*.yml` workflow or `requirements-dev.in` / `.txt`
(the C++ tool pins). It calls the reusable workflows `cpp_desktop.yml`, `cpp_quality.yml`, `cpp_android.yml`,
`cpp_ios.yml` and `cpp_parity.yml`.

`cpp-passed` is the one C++ job that branch protection requires: it always runs and fails unless every workflow in
its `needs` succeeded. A new C++ workflow must be added to that list. Pull requests are not filtered by path, because
a required check of a skipped workflow stays pending.

`cpp_parity.yml` (on `ubuntu-24.04`, Python 3.12, `requirements.txt`) runs `make_stage_fixtures.py --check`. When it
fails, the fixtures recorded on the runner are attached to the run as the artifact `parity_data`. Its job `builds`
(P8.2) builds `itb` (linux-gcc, ccache), checks the canonical fingerprints with `canonical_fingerprint.py --check`, runs
`compare_builds.py --itb`, writes the parity report of its output into the job summary and, on failure, keeps the
builds as the artifact `p8_builds`.

`cpp_desktop.yml` configures, builds and tests Release (the Debug presets run in the quality jobs: tidy, sanitizers, coverage), and after each test run writes the parity report
into the job summary (see "Parity metrics"):

| Runner | Preset |
|---|---|
| `windows-2022` | `windows-msvc` |
| `ubuntu-24.04` | `linux-gcc` |
| `ubuntu-24.04` | `linux-clang` |
| `ubuntu-24.04-arm` (arm64) | `linux-clang` |
| `macos-15-intel` (x86_64) | `macos` (x86_64 only) |

- `macos-latest` (arm64) is commented out in the matrix since 2026-12-04: GitHub has too few of these runners (user's
  decision). At Gate P8 (2026-12-31) it was turned on again and GitHub cancelled the job (no runner picked it up), so
  it is off again (user's decision). `ubuntu-24.04-arm` runs the tests on arm64 meanwhile; Apple's compiler and
  libc++ are tested on Intel only, and `ios-device` compiles the arm64 sources.
- The Windows runner is not `windows-latest`: that image has Visual Studio 2026, and the `windows-msvc` preset uses
  the Visual Studio 2022 generator. Moving to 2026 means changing the preset and the development PC together.
- GitHub supports `macos-15-intel` until August 2027; it is the planned end of the Intel macOS job.
- Dependabot (`gitsubmodule`) proposes updates of `cpp/third_party`. Check that a proposed commit is a release tag
  newer than the pinned one before merging it.
- googletest is ignored by Dependabot and updated by hand: its releases since v1.15 are tagged off the default
  branch, so Dependabot proposes the older v1.14.0. To update, run from the repo root with the new tag in place of
  `v1.18.0`:
  `git -C cpp/third_party/googletest fetch --tags`, `git -C cpp/third_party/googletest checkout v1.18.0`, then commit
  `cpp/third_party/googletest` and the version below.

`cpp_quality.yml` (all on `ubuntu-24.04`):

| Job | What it runs |
|---|---|
| `format and source rules` | the pre-commit hooks `clang-format`, `gersemi`, `cpp-source-rules` with the pinned tools |
| `linux-tidy` | preset `linux-tidy` with the pinned clang-tidy: build (all findings) and tests |
| `linux-sanitize` | preset `linux-sanitize`: Clang, ASan + UBSan, every finding fails the test |
| `linux-coverage` | preset `linux-coverage`, tests, then the target `coverage`: gcovr without exception branches (`--exclude-throw-branches`), lines >= 90 %, branches >= 75 % |
| `doxygen` | `doxygen Doxyfile` in `cpp/`: undocumented declarations, parameters or return values are errors |

gcovr and Doxygen come from the runner's Ubuntu packages (apt), so their versions change only with the runner image.
Coverage counts `cpp/src` and `cpp/include`; the branches the compiler adds for exceptions are not counted.

`cpp_android.yml` (on `ubuntu-24.04`, NDK r30 from the runner image, installed with `sdkmanager` if missing):

| Job | What it runs |
|---|---|
| `android-arm64` | configure and build (no tests: the x86_64 runner cannot run an arm64 emulator) |
| `android-x86_64` | configure, build, then `cpp/tools/run_android_tests.py` on an API 28 emulator with KVM (`reactivecircus/android-emulator-runner`; its output is saved to a file and then printed), then the parity report of that output into the job summary |

`cpp_ios.yml` (on `macos-26-intel`, Xcode 26.6 chosen with `DEVELOPER_DIR`):

| Job | What it runs |
|---|---|
| `ios-device` | configure and build, arm64, unsigned (no tests: the runner has no iPhone) |
| `ios-simulator` | configure, build, then `cpp/tools/run_ios_simulator_tests.py` on an iPhone simulator of the newest installed iOS (x86_64 half of the universal build; output also saved with `tee`), then the parity report of that output into the job summary |

- Intel, because GitHub has too few macOS arm64 runners (user's decision 2026-12-05). Xcode 27 is offered on arm64
  runners only (preview image). Apple's arm64 simulator is therefore not tested in CI.
- A newer runner image may drop Xcode 26.6: the job's step "Tool versions" (last, only after a failure) lists what it
  has. Change `DEVELOPER_DIR` and the version below together.

## Android

The presets use the NDK's own toolchain file from `ANDROID_NDK_HOME`, `ANDROID_PLATFORM=android-28`,
`ANDROID_STL=c++_shared`, Release (assertions on in the tests). There are no Android test presets: CTest runs on the
build machine. With the NDK, Ninja and one device or emulator in `adb devices`, from the repo root:

```
cmake -S cpp --preset android-arm64
cmake --build cpp/build/android-arm64
python cpp/tools/run_android_tests.py --preset android-arm64
```

The script copies the test programs, `libc++_shared.so`, the test data and the parity fixtures to
`/data/local/tmp/itb_tests` and runs the programs there.

## Android app (P9.2)

`cpp/platforms/android` is a Gradle project (Kotlin DSL, version catalog `gradle/libs.versions.toml`, wrapper 9.9.4):

| Module | What it is |
|---|---|
| `library` | The AAR. `src/main/cpp/CMakeLists.txt` (started by `externalNativeBuild`) adds `cpp/` as a subdirectory and builds `libitb_android.so` = `itb::capi` + `itb_jni.cpp` (Release, `c++_shared`, no debug information, arm64-v8a and x86_64; `-Pitb.abis=x86_64` builds one). Kotlin: `ImageToBricks.build(context, glbFile, outDir, options)` (options as the C API's JSON: `"target-studs" to 12`, `"hollow" to true`), `BuildResult` (pieces, layers, files, warnings, `firstLayerMap`, `instructionsPdf`, `modelJson`), `ModelFingerprint`, `ImageToBricksException` (the command line's own message). |
| `app` | The test app: one activity with a Compose screen. The robot, frog and bear GLB and `stock.csv` are copied from `tests/fixtures/public` into the assets at build time, the golden robot fingerprint from `cpp/tests/parity_data/golden` into the test assets; the font comes from `assets/fonts` through the library. |

How a build runs: `ImageToBricks.build` installs the font (`FontInstaller`: assets to `filesDir/itb_fonts`), adds
`font-dir`, and runs `NativeBridge.build` on a thread of its own with a 64 MB stack (the build recurses, a Java thread
has about 1 MB; the thread is also the one that builds, so builds never overlap). `NativeBridge` is the JNI side: two
functions over `itb_build` / `itb_last_error`, which keep their strings per thread, so both are called on that thread.
`NativeBridge` is an internal object with public members, because Kotlin mangles the names of `internal` members and
JNI finds them by name (`Java_com_rinoreyns_imagetobricks_NativeBridge_build`). Strings cross JNI as modified UTF-8
(fine for file names in the basic plane). A failed build returns NULL, which becomes an `ImageToBricksException`.

Build and test (JDK 21, Android SDK with platform 37.2, NDK r30, CMake 3.31.6, `ANDROID_HOME` or `local.properties`):

```
cd cpp/platforms/android
./gradlew testDebugUnitTest assembleDebug          (gradlew.bat on Windows; the APK: app/build/outputs/apk/debug)
./gradlew connectedCheck                           (an emulator or a phone in `adb devices`)
./gradlew installDebug                             (P9.4: the app on a real phone, steps below)
```

Tests: Kotlin unit tests on the JVM (option JSON, report reading, fingerprint, settings, file names), instrumentation
tests on a device: `RobotFingerprintTest` builds the robot with the options of its golden case and compares the
canonical fingerprint with `golden/robot.fingerprint.txt`; `ImageToBricksErrorTest` checks the errors and the font.
CI (`cpp_android.yml`, one job per ABI): Gradle compiles the C++ once (`-Pitb.buildTests=true` adds the GoogleTest
programs to the same CMake tree), builds the app and the test APKs and runs the Kotlin unit tests; x86_64 then runs on the
API 28 emulator the C++ test programs (`cpp/tools/run_android_tests.py --build-dir <that tree>`, with the parity report)
and `connectedCheck`; arm64-v8a is compiled only. The presets `android-arm64` / `android-x86_64` stay for building by
hand (`run_android_tests.py --preset ...` as above), they are not run in CI any more.

### The screen (mock-up approved by the user, 2027-01-01)

One screen; the model card stays on top, the lower part changes with the build.

```
1. Start                     2. Building                   3. Result
+-------------------------+  +-------------------------+  +-------------------------+
| Image to Bricks         |  | Image to Bricks         |  | Image to Bricks         |
| [ Load model (.glb)... ]|  | [ Load model (.glb)... ]|  | Selected: my_figure.glb |
| Selected: my_figure.glb |  | Selected: my_figure.glb |  | Pieces 214   Layers 18  |
| Samples, ready to use   |  | Building...             |  | First layer map         |
| [Robot][ Frog ][ Bear ] |  | [=====>               ] |  | +---------------------+ |
| Options                 |  | [ Building... ] (off)   |  | |   (PNG of layer 1)  | |
|  Target studs   - 12 +  |  +-------------------------+  | +---------------------+ |
|  Hollow (shell 2)   [x] |                               | 2 warnings, 9 files, 1.8 s
|  Instruction PDF    [x] |                               | [ Open PDF ]            |
| [ Build ]               |                               | [ Back to model choice ]|
+-------------------------+                               +-------------------------+
```

Robot, frog and bear are bundled and turned 90 degrees round x as in the golden builds; a loaded file is not turned.
The bar of screen 2 has no end because the C API reports no progress. Open PDF hands the file to an external viewer
through a `FileProvider` (a toast says so when no viewer is installed); a failed build shows the message above the
options.

### The look after the first phone run (P9.2c, mock-up approved by the user, 2027-01-01)

The screens are the same three; the look and the result screen changed.

```
1. Start                        3. Result (3D, or Flat with Front / Back / Left / Right)
+---------------------------+   +---------------------------+
| Image to Bricks           |   | Image to Bricks           |
| [red][yellow][teal]... strip|  | [ strip of coloured bricks ]|
| [ Load model (.glb)... ]  |   | Model  Robot  Pieces Layers|
| Selected: Robot           |   |               424    48    |
| [Robot][ Frog ][ Bear ]   |   | [  3D  ][ Flat ]           |
| Width in studs     - 12 + |   | +-----------------------+ |
|  (what it means)          |   | |  picture, white       | |
| Hollow               [x]  |   | +-----------------------+ |
|  (what it means)          |   | [Front left][Front right]  |
| Stand                [x]  |   | [Back left][Back right]    |
| Instruction PDF      [x]  |   | 1 warning: (its text)      |
| [ Build ]                 |   | [ Open PDF ]               |
+---------------------------+   +---------------------------+
```

Dark theme (night blue, yellow buttons, teal choices). The app icon is an adaptive vector icon: a corgi whose right half is built of bricks, on teal. Every option has a line under its name. The result shows the
pictures the C++ build writes anyway: four drawn views and four flat views, each cropped of its axis numbers and title.
A warning shows its text; the "unstable without a base" line names the Stand switch (on by default, a 2 plate base).
The first layer map is no longer shown (`BuildResult.firstLayerMap` stays in the library).

### Android app on a real phone (P9.4)

Done by the user on a Nothing Phone (2), 2027-01-01 (robot: 1.8 s, 392 pieces, 46 layers).

1. On the phone: Settings, About phone, Nothing OS; tap "Build number" seven times; then Settings, System, Developer
   options, switch on "USB debugging".
2. Connect the phone with a USB cable and allow "USB debugging" for this computer on the phone.
3. `adb devices` shows the phone as `device` (`adb` is in the SDK's `platform-tools`).
4. From the repository root: `cd cpp\platforms\android`, then `gradlew.bat installDebug -Pitb.abis=arm64-v8a` (Linux and
   macOS: `./gradlew ...`). The app "Image to Bricks" appears on the phone.
5. Choose Robot (or any .glb), keep the options, tap Build, then Open PDF for the instructions.

## iOS

The presets use CMake's Xcode generator with `CMAKE_SYSTEM_NAME=iOS`, Release (assertions on in the tests), plain
command-line test programs instead of app bundles, and no code signing. The deployment target is 16.3, not lower:
`std::format` formats floating point through `std::to_chars`, which Apple's libc++ has from iOS 16.3 (user's yes
2026-12-05). There are no iOS test presets: CTest runs on the build machine. On a Mac with Xcode and CMake, from the
repo root:

```
cmake -S cpp --preset ios-simulator
cmake --build cpp/build/ios-simulator --config Release
python3 cpp/tools/run_ios_simulator_tests.py
```

The script picks an iPhone of the newest installed iOS, boots it and runs the test programs with `xcrun simctl spawn`;
the simulator shares the Mac's file system and stays booted. On an Apple silicon Mac it runs the arm64 half of the
build.

## iOS package and app (P9.3)

`cpp/platforms/ios` holds the Swift package `ImageToBricks` and the SwiftUI test app; both sit on the C API
(`itb_capi.h`), like the Android library.

| Part | What it is |
|---|---|
| `ItbCapi.xcframework` | Not in git. `cpp/tools/build_ios_packages.py xcframework` configures the presets `ios-device` and `ios-simulator` in `cpp/build/xcframework/<preset>` (tests off), builds the target `itb_capi` (CMake builds everything it links first), merges the static libraries it finds in the `Release-<sdk>` folders with `xcrun libtool -static` and packs both results with the header `itb_capi.h` and the module map (`cpp/platforms/ios/xcframework/module.modulemap`, module `ItbCapi`). |
| `ImageToBricks` | The Swift package (binary target `ItbCapi`, links `c++`). `ImageToBricks.build(glbFile:outDir:options:fontDirectory:)` is `async`: it runs on a thread of its own with a 64 MB stack (the build recurses), one build at a time; a failed build throws `ImageToBricksError` with the message of `itb_last_error`. Options are `[String: OptionValue]` (literals: `"target-studs": 12`, `"hollow": true`). `BuildResult` finds the first layer map, the PDF and the model file; `ModelFingerprint` is the canonical fingerprint. |
| `App` | `project.yml` for XcodeGen (the `.xcodeproj` is not in git); one screen in three steps: choose (load a GLB with the file picker, robot / frog / bear as samples, stepper for the target studs, switches for hollow and the PDF, Build), building, result (piece and layer counts, first layer map, Open PDF through the share sheet, back). A failed build shows its message above the options. The samples and the font come from the repository into the bundle. |

The font folder is a parameter of the package (the app passes its bundle, where `DejaVuSans.ttf` lies in the root); the
package has no resources of its own.

The tests of the package read the repository files (robot, `stock.csv`, golden fingerprint, font) through the path of
their own source file (`#filePath`): the tests are compiled on the Mac and the simulator reads the Mac's file system.

On a Mac with Xcode, CMake and XcodeGen (`brew install xcodegen`), from the repo root:

```
python3 cpp/tools/build_ios_packages.py xcframework
python3 cpp/tools/build_ios_packages.py test-package
python3 cpp/tools/build_ios_packages.py test-app
```

`--simulator-architectures x86_64` builds the simulator half for an Intel Mac only (CI does; the default is
`arm64;x86_64`). The app can then be opened in Xcode: `cd cpp/platforms/ios/App`, `xcodegen generate`, open
`ImageToBricksApp.xcodeproj`. CI: the job `swift` of `cpp_ios.yml`.

## Format and lint

| Check | Settings | Runs |
|---|---|---|
| clang-format | `cpp/.clang-format` | pre-commit, every platform |
| gersemi (CMake) | `cpp/.gersemirc` | pre-commit, every platform |
| source rules (PLAN.md 5.5) | `cpp/tools/check_source_rules.py` | pre-commit, every platform; tests in `tests/` |
| clang-tidy | `cpp/.clang-tidy`, `cpp/tests/.clang-tidy` | preset `linux-tidy` (venv active), CI |
| Doxygen | `cpp/Doxyfile` | CI |

The tools come from `requirements-dev.txt`. `requirements-dev.txt` is compiled on Linux with Python 3.12.

## Pinned versions (in use)

| Item | Version |
|---|---|
| C++ standard | C++20, no compiler extensions |
| CMake | >= 3.28, presets schema 6 |
| Windows | Visual Studio 2022 generator, x64 |
| Linux | tested with GCC 13.3.0, Clang 18.1.3, Ninja 1.11.1 |
| Android NDK (LTS) | r30 (30.0.16248370), pinned in `cpp_android.yml` and `libs.versions.toml` |
| Android Gradle plugin / Gradle / Kotlin | 9.5.3 / 9.9.4 (`gradle-wrapper.properties`) / 2.5.0 (P9.2, `cpp/platforms/android/gradle/libs.versions.toml`) |
| Android project | compileSdk 37.2 (Compose 1.13 needs 37.1 or later), minSdk 28, JDK 21, CMake 3.31.6 |
| Android minimum | API 28 (`ANDROID_PLATFORM` of the presets; the CI emulator runs this level) |
| Xcode (iOS) | 26.6, from the `macos-26-intel` runner image, pinned in `cpp_ios.yml` |
| iOS deployment target | 16.3 (`CMAKE_OSX_DEPLOYMENT_TARGET` of the presets) |
| googletest | v1.18.0 (submodule) |
| cgltf | v1.15 (submodule) |
| nlohmann/json | v3.12.0 (submodule, shallow; single header; `itb::core` writes and reads the model file with it, the tests read the fixtures with it) |
| picosha2 | v1.0.1 (submodule; single header; target `itb::picosha2`, used by the parity tests only) |
| nanoflann | 2.1.1 (submodule, Dependabot #84; single header; target `itb::nanoflann`, used by `itb::colours` only, P4.1a) |
| libharu | v2.4.6 (submodule; target `itb::haru`, our `hpdf_config.h` in `third_party/libharu_config`; used by `itb::instructions` only, P7.5) |
| zlib | v1.4 (submodule; target `itb::zlib`, libharu's compression, P7.5) |
| CLI11 | v2.7.2 (submodule; single header; target `itb::cli11`, used by `itb::cli` only, P8.1) |
| stb | submodule at commit 21866938 (no releases; `stb_image`, `stb_image_write`, `stb_truetype`; targets `itb::stb` and `itb::stb_drawing`) |
| clang-format, clang-tidy, gersemi (PyPI wheels) | the pins are in `requirements-dev.in` (compiled to `requirements-dev.txt`); this document does not repeat them |
| gcovr, Doxygen | the Ubuntu 24.04 packages (CI only, not pinned here) |

## C API (P9.1)

`cpp/include/itb/capi/itb_capi.h` is plain C, so Kotlin (JNI), Swift and Python (`ctypes`) can call it. Two functions:

- `const char* itb_build(glb_path, options_json, outdir)`: does what `itb <glb_path> <options> --outdir <outdir>` does and
  returns `{"pieces": N, "layers": N, "files": [...], "warnings": [...]}` (`files`: paths below `outdir`, sorted, with
  "/"; `warnings`: the run's lines that contain "WARNING"). NULL on failure.
- `const char* itb_last_error()`: the message of the thread's last failed call, "" otherwise.

How it works, in four small steps (each a function of its own): `option_words` turns the JSON object into command-line
words with `option_specs()` (flag: `true` adds it, `false` / `null` leave it out; value: number or string; list: array,
one word group per element; pair: array of two; `--outdir` is refused because it is the third argument); `itb_capi.cpp`
puts the model file first and `--outdir` last; `itb::cli::run_command_line` reads, checks and runs it (the same code as
the program, so a wrong value gets the command line's message); `build_report_json` writes the report from
`CommandResult::summary` (`RunSummary` of `run_build`), the files of the folder and the printed lines. No exception
leaves the C functions.

Memory: the returned strings live in a per-thread `ThreadState` (`thread_local`, a function-local object so that no
non-const global exists) and stay valid until the thread's next call, so there is nothing to free and no ownership to
get wrong; Kotlin, Swift and ctypes copy them at once. One process should build one model at a time.

Shared library (desktop, not Android or iOS): the target `itb_capi_shared` (`libitb_capi.so`, `libitb_capi.dylib`,
`itb_capi.dll`) compiles the same three files; `CMAKE_POSITION_INDEPENDENT_CODE` is ON for every target so that the
static modules link into it. `cpp/tools/itb_capi.py` loads it with `ctypes` (`find_library`, `load_library`, `build`);
`tests/test_cpp_capi.py` is skipped when the library is not built (`ITB_CAPI_BUILD_DIR` names another build folder).
Android links the static module `itb::capi` into its own library (P9.2); for iOS, `build_ios_packages.py` merges it with everything it links into one static library for the XCFramework (P9.3).

The font of the pictures is a file that the C++ code reads; its folder is compiled in (`ITB_FONT_DIR`). The C++-only
option `--font-dir DIR` (not in `model_to_bricks.py`) names another folder at run time: an Android app knows its files
folder only when it runs. `itb_build` takes it like every option (`{"font-dir": "/data/user/0/.../files/itb_fonts"}`).

## Platforms

| Platform | State |
|---|---|
| Linux (GCC, Clang; x86_64 and arm64) | built and tested, in CI with clang-tidy, sanitizers and coverage (x86_64); arm64 with Clang, Release |
| Windows (MSVC) | built and tested by the user, in CI |
| macOS (arm64, x86_64) | in CI on x86_64 (`macos-15-intel`); the arm64 job stays off (no GitHub runners; tried at Gate P8, cancelled); arm64 checked on the user's Mac (P10.1, 2027-01-02: ctest green, 3002 metrics in tolerance, 13 of 13 builds equal) |
| Android (arm64-v8a, x86_64) | in CI; tests run on the x86_64 emulator; the test app built the robot on a real phone (P9.4) |
| iOS (device arm64, simulator) | in CI; tests run on the x86_64 simulator only; no real iOS device (PLAN.md section 1) |

## Raster (P7.2)

The software renderer of the instruction pictures (`rgb_image.hpp`, `drawing.hpp`, `text.hpp`, `png_writer.hpp`). Python
draws with Pillow (`Image.new("RGB")`, `ImageDraw.line`, `.polygon`, `.rectangle`, `.text`); the pictures are E2 (same
content, not same pixels), but the drawing rules follow Pillow's for integer coordinates, so that a cell outline or an
isometric face lands on the same pixels. Everything is integer or single-precision arithmetic with no library call
whose result depends on the platform, so a picture is the same on every platform (the font is a file of the program,
`assets/fonts/DejaVuSans.ttf` at the repository root, its licence next to it; since P7.5 Python draws with the same file).

- **`RgbImage`**: 8-bit RGB, row by row, at least 1 x 1. Drawing outside the picture is cut off, as in Pillow; reading a
  pixel outside is an error. `blend_pixel` mixes by coverage 0..255, rounded to nearest. `pixel_position_of(x, y)` is the
  pixel Pillow draws at a floating-point coordinate (the fraction is cut toward zero, not rounded).
- **Lines**: `draw_line` width 1 is Bresenham from the first end to the second with Pillow's rule (a tie steps the minor
  axis; the pixels differ when the ends are swapped, as in Pillow). Width 2 and more is Pillow's `ImagingDrawWideLine`: a
  polygon of four corners, the line moved sideways by half its width, the offsets rounded with Pillow's two roundings
  (half away from zero for the far side, toward zero for the near side). `draw_polyline` joins lines and rounds the
  corners of a wide one with a disc of radius (width - 2) / 2 (Pillow's `joint="curve"` is a pie slice: width 3 gives the
  same pixels, width 4 differs by about 2.5 pixels in the corners).
- **`fill_polygon`**: even-odd, edges included. Each row takes the crossings of the non-horizontal edges (single precision,
  `(row - y0) * dx + x0` with `dx = (x1 - x0) / (y1 - y0)` like Pillow's `Edge`), counts a corner once when the outline
  goes through the row there and twice when it turns back, and fills from the left crossing rounded half away from zero
  to the right crossing rounded half toward zero; horizontal edges are painted as they are. Exact for the faces of the
  isometric views and the outlines of cells (vertical and horizontal edges, 2:1 slopes); a random polygon matches in
  88 % of the cases, and a miss is an edge pixel or two (Pillow adds a pixel at the top and bottom corners of a thin
  sliver; not ported).
- **`draw_rectangle`**: `BoxStyle` (fill, outline, outline width). The border grows inward; Pillow's result for a border
  wider than half the box is a shape outside the box that no picture asks for, so here such a border covers the box.
- **`Font`**: stb_truetype, `size_pixels` = the em square in pixels (`ImageFont.truetype(name, size)`), the anchor is
  Pillow's "la" (`y` = the ascender line, rounded up like FreeType's metrics). The pen advances by the glyph's advance
  and the `kern` table (DejaVuSans has one; Pillow with Raqm uses GPOS, and the widths agree on every text we tried),
  each glyph sits at the rounded pen position, and its anti-aliased coverage is mixed over the picture. `measure` is
  `ImageDraw.textbbox((0, 0), text)`: left 0 (or the glyph's left side when it reaches left, as for "To"), top and
  bottom of the ink, right at the end of the advance. UTF-8 input; bytes that are not UTF-8 are an error. stb does not
  check a font file: only the program's own file is meant for `Font::from_file`.
- **PNG**: `encode_png` (stb_image_write, its own compressor, so the same bytes on every platform; Pillow's PNG has other
  bytes and the same pixels) and `write_png`, which uses `write_binary_file`.
- **stb**: `third_party/stb_drawing_implementation.cpp` compiles stb_truetype and the PNG writer (memory only) into
  `itb::stb_drawing`, linked by `itb::instructions` only; stb_image's decoder stays in `itb::stb`.

Tests: `drawing_test.cpp` holds 13 small pictures drawn by Pillow 13.0 (12 x 9 pixels, as text), `text_test.cpp` the boxes
of Pillow's `textbbox` for nine texts (tolerance 1 pixel: stb and FreeType draw the letters differently), the others test
the image, the blend, the cut-off, the errors and the PNG round trip (decoded by `decode_png_texture`). A throw-away
fuzz against Pillow (random lines, polygons, rectangles, polylines) gave the figures above; it is not committed.

## Views and maps (P7.3)

The pictures of the instructions, drawn with the raster module: `view_sides.hpp`, `piece_colours.hpp`, `elevation.hpp`,
`iso_render.hpp`, `layer_map.hpp`, `layer_below.hpp`, `map_legend.hpp`, `build_maps.hpp`. E2 (same content as Python's
Pillow pictures, not the same text pixels), the shapes and lines land on the same pixels (fuzz in archive/STATUS_history.md). A piece is
named by its index in the caller's `std::vector<PlacedBrick>` (Python's `id(piece)`): `MapMarks::floating`, the
sub-assembly marks and the lists of a map are sets and lists of indices, and `brick_at` is the one place that checks an
index. Every function takes the `Font` it draws with (the font file is the program's own, `assets/fonts`).

- **`view_sides`**: the four sides of the figure from `--front` ("-y", "+y", "-x", "+x"; an unknown value is an error,
  `front_or_default` falls back to "-y"): `side_vector` (where the camera stands), `figure_left_vector`,
  `screen_right_vector`, `diagonal_view_name` ("front-left"). `GroundVector` is a pair of -1, 0, 1.
- **`piece_colours`**: `colour_rgb(id)` is the colour of a piece on a map and in an isometric view (the palette's display
  hex, royal blue `#4169e1` for an id that is not in the palette). The elevation views use the palette's own RGB
  instead (magenta for an unknown id), as Python does: two functions, two defaults.
- **`elevation`**: `colour_cube` (colour id per cell of the model grid), `project_nearest` (the nearest filled cell on each
  line of sight, the camera on one of four sides; the base plates and the margin are cut off), `render_view` (22 pixels
  per stud, 9 per plate, the z numbers every 5 layers, the stud numbers on top, cropped to the figure with one empty
  cell around it) and `save_elevations` (`<name>_view_front|back|left|right.png`). The title and the numbers are DejaVu Sans
  10 px, in Python too since P7.5.
- **`iso_render`**: a `VoxelScene` (filled cells, a colour per cell, optional piece ids) turned by the view number (0 .. 3)
  and drawn as the three visible faces of every cell, far to near (`stable_sort` by depth, like Python's), shaded 0.80 /
  0.62 / 1.0, lines only from 6 pixels per stud and, with piece ids, only on the edges between different pieces;
  `IsoView` holds pixels per stud, camera elevation, title, the frame size (the full model when steps are drawn, so that
  the steps line up), outline and background; `side_by_side` and `grid_2x2` combine pictures. The projection uses the
  same formulas as Python's numpy code in `double`; numpy's `matmul` (BLAS) is not bit-reproducible, so about 10 % of
  random small scenes differ in a few edge pixels (a corner on a pixel border, two faces with the same depth): the E2
  limit. Without an outline colour no line is drawn, also with piece ids (Python would draw white lines).
- **`layer_map`**: the top-down map of some pieces (`LayerMapRequest`: the piece list, the drawn pieces, the region in
  studs and the pixels per stud, the title, `MapMarks`, the colour function): title row, FRONT arrow, stud grid with
  the axis numbers counted from the base plate corner (a darker line every 5 studs), rectangles with their label ("2x4",
  "B" for a brick, only the length in a 1-wide piece), L pieces (the outline of the box without the notch quadrant, the
  label "L" moved a quarter stud away from the notch), hold marks for pieces that float (red outline, "!"), pieces of
  the layer below faded, and pieces that come with a sub-assembly (faded, outlined in the sub-assembly's colour, its name
  in the middle). `MapMarks` and `MapFrame` are plain structs; their helpers (`is_continuing`, `cell_box`,
  `piece_outline`) are free functions.
- **`layer_below` / `map_legend`**: the layer below drawn hatched (a diagonal line every 9 pixels, 2 wide, dashed
  outlines, light colours darkened; Python composites an alpha layer that only has the values 0 and 255, so two
  pictures, the ink and the opaque mask, replace it) with the studs of the current layer cleared; the legend under the
  map (place now, brick from below continues, layer below, hold, sub-assembly) wraps to new rows by the text width
  (`Font::advance_width`, cut to whole pixels like `int(getlength)`) and adds 30 pixels per row.
- **`build_maps`**: `BuildMapContext` (the model, the `analysis::Build`, the pieces by covered layer, the options),
  `pieces_drawn_on_layer` (what is on the model while the layer is built: not the pieces of a sub-assembly that is placed
  later), `pieces_hatched_below`, `subassembly_marks_on_layer`, `shown_region` (the studs of the drawn and the hatched
  pieces plus a margin, clipped to the grid) and `draw_build_layer_map`.
- **Changes in the raster module**: `fill_polygon` counts the crossing at the end of an edge twice when the next edge is
  horizontal (the rule of Pillow's scan converter that an L piece needs); `Font::advance_width` returns the unrounded
  advance.

Tests: a small Pillow picture per kind of piece, mark and view in the unit tests (`picture_compare.hpp` compares a
cut-out of the picture with a text; `?` ignores a pixel next to a text, where stb and FreeType differ), the frame, size
and colour rules as numbers, `build_maps_test.cpp` on a small build with a sub-assembly, and the parity test
`view_fixture_test.cpp`: the width and height of the four views and the 45 layer maps of the golden robot against
`parity_data/views/robot_picture_sizes.txt` (`cpp/tools/parity/view_fixtures.py`, drawn with the repository font).

## Step pictures (P7.4)

The pictures `save_outputs` writes before the PDF, drawn with the views and maps of P7.3: `scene_cells.hpp`,
`layer_names.hpp`, `step_pictures.hpp`, `subassembly_pictures.hpp`. E0 for the file names, the picture sizes and the
scenes handed to `iso_render`; E2 for the pixels (text is stb_truetype; iso corners as in P7.3). Pieces are named by their
index in the caller's `std::vector<PlacedBrick>`; a piece list (`build.pieces`, `all_pieces(n)`) is a list of indices.

- **`scene_cells`**: `cells_covered_by_pieces`, `cells_coloured_by_pieces` (`colour_rgb`, black where no piece is),
  `piece_numbers_by_cell` (the number is the position in the given list + 1, so a sub-assembly's view numbers its own
  pieces as Python does) and the step-picture helpers: `faded_in_single_precision` (Python's
  `(c.astype(np.float32) * 0.45 + 255 * 0.55).astype(np.uint8)`: single precision, cut toward zero; for these constants
  `double` gives the same 256 values), `faded_except_layer` (every layer faded but the step's; the layers above it are
  cut off anyway), `cells_without_later_subassemblies` (the direct sub-assemblies with `join_layer > layer` taken away,
  Python's `z < join_layer`), and `SceneCut` / `cut_scene` (Python's `[z0:z1, y0:y1, x0:x1]` of the cells, colours and
  numbers).
- **`layer_names`**: `layer_label` ("Base layer 1 / 2", "Layer 3 / 40") and `layer_name` (the label without " / n",
  the page heading of the PDF and the owned-layers CSV).
- **`step_pictures`**: `NamedPicture` (a path relative to the folder of the group, as Python's `outdir`, and the
  picture). `build_layer_pictures` (`layer_001.png`; the region is `shown_region` with 2 studs of margin, else
  `map_region` without a plan, else the layer's cells), `isometric_view_pictures` (`<name>_isometric_<view>.png` for
  `isometric_view_names` = the four cameras named from the figure, then `<name>_isometric_overview.png`, `grid_2x2`),
  `cumulative_layer_pictures` (`step_001.png`: `cumulative_layer_scene` = the model through the layer, the earlier
  layers faded, the sub-assemblies only from their join layer, cut to the columns and rows the model fills; 14 pixels
  per stud, titled with `layer_label`). Every isometric picture uses `outlined_iso_view` (Python's `IsoView` defaults,
  outline (30, 30, 30)). A layer without a cell gets no picture. `write_pictures` writes a group into a folder (the
  caller gives Python's folders: `layers`, `layers/subassemblies`, `layers/cumulative`).
- **`subassembly_pictures`**: `footprint_region` (the studs plus 2, widened evenly to at least 9 and moved back into the
  grid, `_span_with_minimum`), `is_inline`, `inline_step_labels` ("3a"), `step_title` ("S1 step 3/14"),
  `subassembly_step_scene` (the sub-assembly's own build from its lowest layer through the step, earlier steps faded,
  its own sub-assemblies only once placed; the frame is the whole sub-assembly) and `subassembly_pictures`
  (`<S>_step_NN.png` for every step of every sub-assembly in `all_subassemblies` order, `<S>_view_NN.png` after it for
  a big one; the maps of a small one have no legend, an inline one is titled "3a: 1/2").

Tests: unit tests on small models (`tail_model.hpp` is `tail_model(with_inner_nub=True)` of
`tests/test_subassemblies.py`: a big sub-assembly with an inline one), all expected values printed by the Python package;
the parity test `step_picture_fixture_test.cpp` against `parity_data/views/robot_step_pictures.txt`
(`cpp/tools/parity/step_picture_fixtures.py`): the path, width and height of every picture of the golden robot in
Python's order, and for every isometric picture the first 16 hex digits of the sha256 of its scene (shape as three
little-endian `uint32`, the cells, then colour and little-endian `int32` piece number of each filled cell; empty cells
are never drawn, so their colours are left out). The tool records Python's real calls: `fast_render.iso_render` and
`Image.save` are wrapped while the four `generate_*` functions run, so the file follows the package, not a copy of it.

## Instruction PDF (P7.5)

The PDF `save_outputs` writes after the pictures (`<name>_instructions.pdf`), made with libharu. Python makes it with
reportlab's platypus (`SimpleDocTemplate`, `Paragraph`, `Table`, `Image`, `KeepTogether`); the C++ port runs the same
layout arithmetic, so every text, line, box and picture lands where reportlab puts it (checked to 0.01 pt on the three
golden builds, see archive/STATUS_history.md, P7.5). E2: the PDF bytes differ (other writer, other compression).

- **Blocks** (`flowables.hpp`): `Paragraph` (spans of text with a weight and a colour; `ParagraphStyle` = the
  reportlab styles the instructions use), `ParagraphLayout` (a paragraph broken into lines; the part of a split
  paragraph), `Spacer`, `Table` (text cells only; backgrounds; reportlab's line commands `GRID`, `LINEABOVE`,
  `LINEBELOW`, `LINEBEFORE`, `LINEAFTER`, `INNERGRID`; fixed row heights after a split), `BlockRow` (one row whose cells
  hold paragraphs, pictures and tables, without lines: the top row of a layer page and the map rows), `Picture`
  (`proportional_picture` = `Image(kind="proportional")`), `PageBreak` and `KeepTogether` (of `KeptBlock`s). The block
  types do not nest (a cell holds no `BlockRow`, a kept-together list no `KeepTogether`), so no function and no copy of
  a block calls itself (`misc-no-recursion`). `wrap_flowable`, `space_before` / `space_after`, `draw_flowable` and
  `split_flowable` are reportlab's `wrap`, `getSpaceBefore` / `getSpaceAfter`, `drawOn` and `split`.
- **Text** (`paragraph.hpp`, `pdf_fonts.hpp`): Helvetica and Helvetica-Bold, the standard PDF fonts, with Adobe's
  widths (reportlab's tables) over WinAnsiEncoding (`win_ansi_text`). Line breaking is reportlab's: one span is its
  simple case, several spans its fragment case (adjacent spans of the same style merged first, as reportlab makes one
  fragment of the text between two tags); spaces may shrink by `SPACE_SHRINKAGE`, a squeezed line narrows its spaces.
- **Tables** (private `table_layout.hpp`): row heights from the cells (12-point leading, 3 and 6 points padding), row
  positions summed bottom up with Kahan's compensation (reportlab's `_rowpositions`), the cells drawn after the
  backgrounds and the lines after the cells, one command at a time. A split keeps the rows that fit and rewrites the
  line commands as reportlab's `_splitLineCmds`, `_cr_0` and `_cr_1_0` do (a `GRID` over the split becomes a box of
  single lines, a line under the first part and one over the second).
- **Pages** (`page_flow.hpp`): `lay_out_pages` is `SimpleDocTemplate` on Letter with 36-point margins and one frame (6
  points padding): the space before a block merges with the space after the one above, none at the top of a page; a
  block that does not fit is split, else moved to the next page once (a block too big for a page is an error); a
  kept-together list starts a new page when it does not fit and the page has something on it. Tables, block rows and
  pictures are centred. A `PdfPage` is a list of items (`PageText`, `PageRectangle`, `PageLine`, `PagePicture`), drawn
  in that order.
- **Instruction pages**: `parts_table` (rows counted in the order of the pieces, sorted by colour name, height, L, long
  and short side; columns Colour / Size / Type / Count, or Need / Own / Buy with ownership, a Buy count in red),
  `instruction_notes.hpp` (`ownership_paragraph`, `hold_notes`, `place_note`, `skipped_layers_note`,
  `special_part_notes`, `intro_note`, `finished_note`, `describe_build_plan`, `note`), `layer_pages.hpp`
  (`layer_page_flowables`: heading, the top row of parts and view, notes, the map as large as the room left;
  `PictureCatalogue`: pictures by their path in the output folder), `subassembly_pages.hpp` (`pages_before_layer`: the
  shared page of the compact sub-assemblies and the step pages of the big ones; Python's `pages_before_layer` and
  `_big_subassembly_pages` call each other, here the work is a stack) and `instruction_pdf.hpp` (`instruction_story`:
  cover with the isometric overview, the model lines and the DejaVu Sans credit, parts list, then the step pages;
  `instruction_pages`, `write_instruction_pdf`).
- **Writer** (`pdf_writer.hpp`): `write_pdf` draws the items with libharu (compression on, fonts in WinAnsiEncoding,
  each picture loaded once as raw RGB) and writes the bytes with `std::ofstream`; a libharu error is an `itb::Error`
  with its code. libharu's `hpdf_config.h` is ours (`cpp/third_party/libharu_config`); `itb::haru` and `itb::zlib` are
  built from the submodules as SYSTEM targets and linked by `itb::instructions` only.

Tests: unit tests of the layout (`pdf_layout_test.cpp`: line breaking, spaces, splits of tables and paragraphs,
kept-together lists, page breaks; the expected values printed by reportlab) and of the pages
(`instruction_pages_test.cpp`); the parity test `pdf_page_fixture_test.cpp` against
`parity_data/views/instruction_pdf_pages.txt` (`cpp/tools/parity/pdf_page_fixtures.py`): for every page of the robot
(with stock) and the bear (without) the count and the first 16 hex digits of the sha256 of each kind of record (text,
picture, rectangle, line: position, size, font, colour and text, rounded to 0.01 pt and 0.001 colour). The tool
records reportlab's own page code (its number format switched to full precision while the package's `save_outputs`
runs) and reads it with a small PDF operator interpreter, so the file follows the package.

## Gate P7 review

How the whole P7 output of a C++ build is put next to Python's (STATUS.md "Gate P7 review"). Nothing it makes is
committed (FX2): both builds and the review pictures go to a new folder of the user's choice.

- **`itb`** (`cpp/apps/itb`, module `itb::cli`): the program with the options of `model_to_bricks.py`; the C++ side of
  the side-by-side run (`itb <model> <golden arguments>`). `itb::pipeline::run_build` builds and `write_outputs` writes
  what `run_pipeline` writes in P7's scope, with Python's names and folders (`layers/`, `layers/subassemblies/`,
  `layers/cumulative/`). Dependencies: `cli` -> `pipeline` -> `instructions`, `base`, `colours`, `packing`, `analysis`,
  `mesh` -> `numeric` -> `core`; CLI11 (`itb::cli11`, header only) is used by `cli` only.
- **`itb_golden_builds`** (static library of `cpp/tests/parity`): `fixture.cpp`, `golden_build.cpp`, `options_json.cpp`,
  the reading of the recorded golden builds, shared by the parity tests. `itb_add_test_data_folders`
  (`cpp/tests/CMakeLists.txt`) gives a target the macros of the test data, parity data and font folders.
- **`cpp/tools/parity/side_by_side.py`**: runs `model_to_bricks.py` (the case's arguments from `golden_cases.json`) and
  the newest `itb` under `cpp/build/*/apps`, then compares the CSV files byte for byte, the pictures by
  name and size, and the PDF by page count and page text (PDFium, `pypdfium2`), rendering every page for the review.
  `side_by_side_pictures.py` draws each pair as Python | C++ | differing pixels (red over the faded Python picture) and
  writes `index.html`. Differing pixels and SSIM are information only (E2); the exit code says whether the E0 / E2
  checks hold.
