itb_add_test(
    itb_unit_tests
    SOURCES command_line_test.cpp consts_test.cpp glb_loading_test.cpp
    DEPENDS itb::cli itb::core itb::mesh
)
