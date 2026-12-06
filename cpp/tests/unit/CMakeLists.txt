itb_add_test(
    itb_unit_tests
    SOURCES
        command_line_test.cpp
        consts_test.cpp
        convolve_test.cpp
        csv_reader_test.cpp
        glb_loading_test.cpp
        grid_test.cpp
        integer_division_test.cpp
        model_json_test.cpp
        ordered_counter_test.cpp
        pairwise_sum_test.cpp
        stock_test.cpp
        unique_test.cpp
    DEPENDS itb::cli itb::core itb::json itb::mesh itb::numeric
)
