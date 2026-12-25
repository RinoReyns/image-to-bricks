# The parity tests: the C++ code against the stage fixtures recorded from the Python pipeline (PLAN.md 4.1).
itb_add_test(
    itb_parity_tests
    SOURCES
        colour_chain_fixture_test.cpp
        colour_cleanup_fixture_test.cpp
        colour_fixture_test.cpp
        colour_grids.cpp
        colour_sampling_fixture_test.cpp
        fixture.cpp
        fixture_test.cpp
        fixture_data_test.cpp
        gap_fix_fixture_test.cpp
        golden_build.cpp
        grid_checks.cpp
        hand_edit_fixture_test.cpp
        layer_packer_fixture_test.cpp
        metric.cpp
        mesh_edit_fixture_test.cpp
        mesh_fixture_test.cpp
        metric_test.cpp
        model_fixture_test.cpp
        numeric_fixture_test.cpp
        options_fixture_test.cpp
        options_json.cpp
        palette_fixture_test.cpp
        random_fixture_test.cpp
        shape_edit_fixture_test.cpp
        stock_fixture_test.cpp
        stock_json.cpp
        surface_colour_fixture_test.cpp
        voxel_chain_fixture_test.cpp
        voxel_fixture_test.cpp
        voxel_grid_fixture_test.cpp
    DEPENDS itb::colours itb::core itb::json itb::mesh itb::numeric itb::packing itb::picosha2
)
target_include_directories(itb_parity_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
