itb_add_module(colours SOURCES closest_point.cpp nearest_triangles.cpp DEPENDS itb::core itb::mesh)
target_link_libraries(itb_colours PRIVATE itb::nanoflann)
