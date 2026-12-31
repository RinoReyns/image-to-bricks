include(GoogleTest)

# Tests keep their assertions in Release: drop NDEBUG from this folder's flags. Adding /UNDEBUG instead makes MSVC
# warn D9025, because the command line then both defines and undefines it.
string(REGEX REPLACE "[/-]DNDEBUG" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")

# Every test program lands in this one folder: cpp/tools/run_android_tests.py runs all it finds there.
set(ITB_TEST_PROGRAM_DIR "${PROJECT_BINARY_DIR}/test_programs")

# The public test files of the Python tests. Android builds name the folder on the device instead (CMakePresets.json),
# where cpp/tools/run_android_tests.py copies them. The iOS simulator reads the Mac's own folder.
set(ITB_TEST_DATA_DIR "${ITB_REPOSITORY_DIR}/tests/fixtures/public" CACHE PATH "Folder the tests read their files from")

# The stage fixtures of the parity tests, found the same way (ARCHITECTURE.md "Test data").
set(ITB_PARITY_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/parity_data" CACHE PATH "Folder of the parity fixtures")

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

# The program itself, where it can run on the build machine; the other platforms test its code in the unit tests. The
# bear is built with the options of its golden case (tests/fixtures/public/golden_cases.json), PDF included.
if(NOT CMAKE_CROSSCOMPILING)
    add_test(
        NAME itb_program.BuildsTheBearWithItsInstructions
        COMMAND
            itb "${ITB_TEST_DATA_DIR}/bear.glb" --rotate-x 90 --target-studs 12 --voxel-supersample 3 --hollow --shell 2
            --colors "Nougat,Light Nougat,Dark Azure,Black,White" --trim-colors "Dark Azure" --trim-snap 12 --base 2
            --base-shape rounded --base-color Green --base-zone "Dark Azure=pond:right:18" --front down --tie-recolor 10
            --cleanup-small --fill-pinholes 3 --anchor-floating 2 --merge-plates --pdf --outdir
            "${CMAKE_CURRENT_BINARY_DIR}/bear_outputs"
    )
    set_tests_properties(
        itb_program.BuildsTheBearWithItsInstructions
        PROPERTIES PASS_REGULAR_EXPRESSION "bear_instructions\\.pdf.*Done\\."
    )
endif()
