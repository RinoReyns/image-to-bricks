itb_add_module(
    colours
    SOURCES
        cell_grid.cpp
        cell_masks.cpp
        closest_point.cpp
        colour_cleanup.cpp
        corner_joins.cpp
        fill_from_nearest.cpp
        gap_fixes.cpp
        gap_spurs.cpp
        mesh_colours.cpp
        nearest_triangles.cpp
        palette_lab.cpp
        palette_matching.cpp
        pinholes.cpp
        region_growing.cpp
        surface_cleanup.cpp
        surface_sampling.cpp
        trim_rings.cpp
        trim_snap.cpp
    DEPENDS itb::core itb::mesh itb::numeric
)
target_link_libraries(itb_colours PRIVATE itb::nanoflann)
