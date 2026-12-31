include(GoogleTest)

# Tests keep their assertions in Release: drop NDEBUG from this folder's flags. Adding /UNDEBUG instead makes MSVC
# warn D9025, because the command line then both defines and undefines it.
string(REGEX REPLACE "[/-]DNDEBUG" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")

# Every test program lands in this one folder: cpp/tools/run_android_tests.py runs all it finds there.
set(ITB_TEST_PROGRAM_DIR "${PROJECT_BINARY_DIR}/test_programs")

# The public test files of the Python tests. Android builds name the folder on the device instead (CMakePresets.json),
# where cpp/tools/run_android_tests.py copies them. The iOS simulator reads the Mac's own folder.
cmake_path(GET PROJECT_SOURCE_DIR PARENT_PATH ITB_REPOSITORY_DIR)
set(ITB_TEST_DATA_DIR "${ITB_REPOSITORY_DIR}/tests/fixtures/public" CACHE PATH "Folder the tests read their files from")

# The stage fixtures of the parity tests, found the same way (ARCHITECTURE.md "Test data").
set(ITB_PARITY_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/parity_data" CACHE PATH "Folder of the parity fixtures")

# The font of the pictures. Android builds name the folder on the device instead (CMakePresets.json), where
# cpp/tools/run_android_tests.py copies it.
set(ITB_FONT_DIR "${ITB_REPOSITORY_DIR}/assets/fonts" CACHE PATH "Folder of the font file the tests draw text with")

# itb_add_test_data_folders(target): the folders of the test files, the parity fixtures and the font, as macros.
function(itb_add_test_data_folders target)
    target_compile_definitions(
        ${target}
        PRIVATE
            "ITB_TEST_DATA_DIR=\"${ITB_TEST_DATA_DIR}\""
            "ITB_PARITY_DATA_DIR=\"${ITB_PARITY_DATA_DIR}\""
            "ITB_FONT_DIR=\"${ITB_FONT_DIR}\""
    )
endfunction()

# itb_add_test(name SOURCES ... DEPENDS ...): one GoogleTest program, with assertions on even in Release builds.
function(itb_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;DEPENDS")
    itb_check_link_order(${name} ${ARG_DEPENDS})
    add_executable(${name} ${ARG_SOURCES})
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${ITB_TEST_PROGRAM_DIR}")
    target_link_libraries(${name} PRIVATE ${ARG_DEPENDS} GTest::gtest_main)
    itb_add_test_data_folders(${name})
    itb_apply_target_rules(${name})
    gtest_discover_tests(${name})
endfunction()

add_subdirectory(unit)
add_subdirectory(parity)
add_subdirectory(gate)

# The program itself, where it can run on the build machine; the other platforms test its code in the unit tests.
if(NOT CMAKE_CROSSCOMPILING)
    add_test(NAME itb_program.PrintsTheTrianglesOfTheRobot COMMAND itb "${ITB_TEST_DATA_DIR}/robot.glb")
    set_tests_properties(itb_program.PrintsTheTrianglesOfTheRobot PROPERTIES PASS_REGULAR_EXPRESSION "Triangles: 33404")
endif()
