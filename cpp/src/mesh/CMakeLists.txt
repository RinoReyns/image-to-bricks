itb_add_module(
    mesh
    SOURCES glb_loading.cpp gltf_json.cpp node_transform.cpp texture.cpp transform.cpp
)
target_link_libraries(itb_mesh PRIVATE itb::cgltf itb::json itb::stb)
