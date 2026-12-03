# itb_enable_static_analysis(target): runs clang-tidy (cpp/.clang-tidy) on every source of one of our own targets while
# it compiles, when ITB_ENABLE_CLANG_TIDY is on (preset linux-tidy). Never directory-wide: third-party code is not
# analysed.
include_guard(GLOBAL)

option(ITB_ENABLE_CLANG_TIDY "Run clang-tidy on our own targets while compiling; every finding is an error" OFF)

if(ITB_ENABLE_CLANG_TIDY)
    # The pinned clang-tidy of requirements-dev.txt is found when its virtual environment is active.
    find_program(ITB_CLANG_TIDY_EXECUTABLE NAMES clang-tidy REQUIRED)
    execute_process(
        COMMAND "${ITB_CLANG_TIDY_EXECUTABLE}" --version
        OUTPUT_VARIABLE ITB_CLANG_TIDY_VERSION_TEXT
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )
    string(REGEX MATCH "version [0-9.]+" ITB_CLANG_TIDY_VERSION "${ITB_CLANG_TIDY_VERSION_TEXT}")
    message(STATUS "clang-tidy: ${ITB_CLANG_TIDY_EXECUTABLE} (${ITB_CLANG_TIDY_VERSION})")
endif()

function(itb_enable_static_analysis target)
    if(ITB_ENABLE_CLANG_TIDY)
        set_property(TARGET ${target} PROPERTY CXX_CLANG_TIDY "${ITB_CLANG_TIDY_EXECUTABLE}")
    endif()
endfunction()
