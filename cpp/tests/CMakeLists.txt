include(GoogleTest)

# Tests keep their assertions in Release: drop NDEBUG from this folder's flags. Adding /UNDEBUG instead makes MSVC
# warn D9025, because the command line then both defines and undefines it.
string(REGEX REPLACE "[/-]DNDEBUG" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")

# Every test program lands in this one folder: cpp/tools/run_android_tests.py runs all it finds there.
set(ITB_TEST_PROGRAM_DIR "${PROJECT_BINARY_DIR}/test_programs")

# itb_add_test(name SOURCES ... DEPENDS ...): one GoogleTest program, with assertions on even in Release builds.
function(itb_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;DEPENDS")
    add_executable(${name} ${ARG_SOURCES})
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${ITB_TEST_PROGRAM_DIR}")
    target_link_libraries(${name} PRIVATE ${ARG_DEPENDS} GTest::gtest_main)
    itb_apply_target_rules(${name})
    gtest_discover_tests(${name})
endfunction()

add_subdirectory(unit)
