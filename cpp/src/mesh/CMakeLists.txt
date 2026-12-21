itb_add_module(
    mesh
    SOURCES
        centroid.cpp
        glb_loading.cpp
        gltf_json.cpp
        mesh_edits.cpp
        node_transform.cpp
        rotation_matrix.cpp
        subdivide.cpp
        texture.cpp
        transform.cpp
        voxel_matrix.cpp
)
target_link_libraries(itb_mesh PRIVATE itb::cgltf itb::json itb::numeric itb::stb)
