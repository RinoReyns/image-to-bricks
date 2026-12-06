# Code coverage of our own targets with gcov, when ITB_ENABLE_COVERAGE is on (preset linux-coverage).
# itb_enable_coverage(target) instruments one target. itb_add_coverage_report() adds the target `coverage`: run it after
# the tests; gcovr prints the report and fails below the minimum line or branch coverage (PLAN.md 3.4).
include_guard(GLOBAL)

option(ITB_ENABLE_COVERAGE "Instrument our own targets for gcov and add the `coverage` report target" OFF)

set(ITB_MIN_LINE_COVERAGE_PERCENT 90) # the same minimum as the Python tests
set(ITB_MIN_BRANCH_COVERAGE_PERCENT 75)

if(ITB_ENABLE_COVERAGE AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "ITB_ENABLE_COVERAGE needs GCC, not '${CMAKE_CXX_COMPILER_ID}'")
endif()

function(itb_enable_coverage target)
    if(ITB_ENABLE_COVERAGE)
        target_compile_options(${target} PRIVATE --coverage)
        # PUBLIC: every program that links an instrumented library needs the gcov runtime.
        target_link_options(${target} PUBLIC --coverage)
    endif()
endfunction()

function(itb_add_coverage_report)
    if(NOT ITB_ENABLE_COVERAGE)
        return()
    endif()
    find_program(ITB_GCOVR_EXECUTABLE NAMES gcovr REQUIRED)
    # The compiler adds an exception edge to every call that can throw. Tests reach only some of them, so they would
    # drown the branches of our own conditions (PLAN.md 5.6, user's yes 2026-12-06).
    add_custom_target(
        coverage
        COMMAND
            "${ITB_GCOVR_EXECUTABLE}" --root "${PROJECT_SOURCE_DIR}" --filter "${PROJECT_SOURCE_DIR}/src/" --filter
            "${PROJECT_SOURCE_DIR}/include/" --exclude-throw-branches --print-summary --fail-under-line
            ${ITB_MIN_LINE_COVERAGE_PERCENT} --fail-under-branch ${ITB_MIN_BRANCH_COVERAGE_PERCENT}
            "${PROJECT_BINARY_DIR}"
        COMMENT "Coverage of cpp/src and cpp/include"
        VERBATIM
    )
endfunction()
