itb_add_module(
    colours
    SOURCES
        closest_point.cpp
        fill_from_nearest.cpp
        mesh_colours.cpp
        nearest_triangles.cpp
        palette_lab.cpp
        palette_matching.cpp
        region_growing.cpp
        surface_sampling.cpp
    DEPENDS itb::core itb::mesh itb::numeric
)
target_link_libraries(itb_colours PRIVATE itb::nanoflann)
