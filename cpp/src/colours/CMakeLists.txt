itb_add_module(
    colours
    SOURCES
        cell_grid.cpp
        closest_point.cpp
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
        surface_sampling.cpp
    DEPENDS itb::core itb::mesh itb::numeric
)
target_link_libraries(itb_colours PRIVATE itb::nanoflann)
