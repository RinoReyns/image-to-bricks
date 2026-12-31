# The parity tests: the C++ code against the stage fixtures recorded from the Python pipeline (PLAN.md 4.1).

# The recorded stages and settings of the golden builds, shared by the parity tests.
add_library(itb_golden_builds STATIC file_text.cpp fixture.cpp golden_build.cpp options_json.cpp)
target_include_directories(itb_golden_builds PUBLIC "${PROJECT_SOURCE_DIR}/tests")
set(ITB_GOLDEN_BUILD_DEPENDS itb::mesh itb::numeric itb::core itb::json)
itb_check_link_order(itb_golden_builds ${ITB_GOLDEN_BUILD_DEPENDS})
target_link_libraries(itb_golden_builds PUBLIC ${ITB_GOLDEN_BUILD_DEPENDS})
itb_add_test_data_folders(itb_golden_builds)
itb_apply_target_rules(itb_golden_builds)

itb_add_test(
    itb_parity_tests
    SOURCES
        anchor_merge_fixture_test.cpp
        assembly_fixture_test.cpp
        base_layout_fixture_test.cpp
        canonical_fingerprint.cpp
        canonical_fingerprint_test.cpp
        build_order_fixture_test.cpp
        cli_options_fixture_test.cpp
        colour_chain_fixture_test.cpp
        colour_cleanup_fixture_test.cpp
        colour_fixture_test.cpp
        colour_grids.cpp
        colour_sampling_fixture_test.cpp
        csv_writers_fixture_test.cpp
        fixture_test.cpp
        full_build_fixture_test.cpp
        fixture_data_test.cpp
        gap_fix_fixture_test.cpp
        grid_checks.cpp
        hand_edit_fixture_test.cpp
        l_accent_fixture_test.cpp
        layer_packer_fixture_test.cpp
        metric.cpp
        mesh_edit_fixture_test.cpp
        mesh_fixture_test.cpp
        metric_test.cpp
        model_fixture_test.cpp
        numeric_fixture_test.cpp
        options_fixture_test.cpp
        packing_chain_fixture_test.cpp
        packing_checks.cpp
        palette_fixture_test.cpp
        pdf_page_fixture_test.cpp
        pass_input.cpp
        picture_fixture.cpp
        piece_rows.cpp
        placement_fixture_test.cpp
        random_fixture_test.cpp
        shape_edit_fixture_test.cpp
        stability_fixture_test.cpp
        stand_fixture_test.cpp
        step_picture_fixture_test.cpp
        stock_fixture_test.cpp
        stock_json.cpp
        surface_colour_fixture_test.cpp
        tie_repair_fixture_test.cpp
        view_fixture_test.cpp
        voxel_chain_fixture_test.cpp
        voxel_fixture_test.cpp
        voxel_grid_fixture_test.cpp
    DEPENDS
        itb::cli
        itb_golden_builds
        itb::pipeline
        itb::base
        itb::instructions
        itb::colours
        itb::packing
        itb::analysis
        itb::mesh
        itb::numeric
        itb::core
        itb::json
        itb::picosha2
)
target_include_directories(itb_parity_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
