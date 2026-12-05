itb_add_module(mesh SOURCES glb_loading.cpp)
target_link_libraries(itb_mesh PRIVATE itb::cgltf)
