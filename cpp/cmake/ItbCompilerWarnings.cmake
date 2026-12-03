# itb_set_warnings(target): the project's warning flags, as errors, on one of our own targets.
# Never applied directory-wide, so third-party targets keep their own flags.
include_guard(GLOBAL)

set(ITB_MSVC_WARNINGS
    /W4
    /WX
    /permissive-
    /external:W0
    /external:anglebrackets
    /w14242
    /w14254
    /w14263
    /w14265
    /w14287
    /we4289
    /w14296
    /w14311
    /w14545
    /w14546
    /w14547
    /w14549
    /w14555
    /w14619
    /w14640
    /w14826
    /w14905
    /w14906
    /w14928
)

set(ITB_GNU_CLANG_WARNINGS
    -Werror
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wsign-conversion
    -Wshadow
    -Wnon-virtual-dtor
    -Wold-style-cast
    -Wcast-align
    -Wunused
    -Woverloaded-virtual
    -Wnull-dereference
    -Wdouble-promotion
    -Wformat=2
    -Wimplicit-fallthrough
    -Wmisleading-indentation
)

set(ITB_GCC_ONLY_WARNINGS
    -Wduplicated-cond
    -Wduplicated-branches
    -Wlogical-op
    -Wuseless-cast
)

function(itb_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE ${ITB_MSVC_WARNINGS})
        target_link_options(${target} PRIVATE /WX)
        set_property(TARGET ${target} APPEND PROPERTY STATIC_LIBRARY_OPTIONS /WX)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE ${ITB_GNU_CLANG_WARNINGS})
        if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            target_compile_options(${target} PRIVATE ${ITB_GCC_ONLY_WARNINGS})
        endif()
        if(NOT APPLE) # Apple's linker has no --fatal-warnings
            target_link_options(${target} PRIVATE -Wl,--fatal-warnings)
        endif()
    else()
        message(FATAL_ERROR "No warning flags known for compiler '${CMAKE_CXX_COMPILER_ID}': use MSVC, GCC or Clang")
    endif()
endfunction()
