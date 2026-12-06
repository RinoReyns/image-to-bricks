itb_add_test(
    itb_unit_tests
    SOURCES
        command_line_test.cpp
        consts_test.cpp
        csv_reader_test.cpp
        glb_loading_test.cpp
        grid_test.cpp
        model_json_test.cpp
        ordered_counter_test.cpp
        stock_test.cpp
    DEPENDS itb::cli itb::core itb::json itb::mesh
)
