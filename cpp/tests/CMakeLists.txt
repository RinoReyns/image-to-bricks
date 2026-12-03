include(GoogleTest)

# Tests keep their assertions in Release: drop NDEBUG from this folder's flags. Adding /UNDEBUG instead makes MSVC
# warn D9025, because the command line then both defines and undefines it.
string(REGEX REPLACE "[/-]DNDEBUG" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")

# itb_add_test(name SOURCES ... DEPENDS ...): one GoogleTest program, with assertions on even in Release builds.
function(itb_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;DEPENDS")
    add_executable(${name} ${ARG_SOURCES})
    target_link_libraries(${name} PRIVATE ${ARG_DEPENDS} GTest::gtest_main)
    itb_set_warnings(${name})
    itb_set_float_rules(${name})
    itb_enable_static_analysis(${name})
    gtest_discover_tests(${name})
endfunction()

add_subdirectory(unit)
