# Adds the third_party/ submodules as SYSTEM directories: their headers never raise our warnings and their targets
# get none of our flags.
include_guard(GLOBAL)

set(ITB_THIRD_PARTY_DIR "${PROJECT_SOURCE_DIR}/third_party")

# itb_require_submodule(file): stops with the command to run when a submodule was not checked out.
function(itb_require_submodule file)
    if(NOT EXISTS "${ITB_THIRD_PARTY_DIR}/${file}")
        message(FATAL_ERROR "cpp/third_party/${file} is missing: run 'git submodule update --init --recursive'")
    endif()
endfunction()

# cgltf is header-only: one source of ours compiles it, into its own target.
itb_require_submodule(cgltf/cgltf.h)
add_library(itb_cgltf STATIC "${ITB_THIRD_PARTY_DIR}/cgltf_implementation.cpp")
add_library(itb::cgltf ALIAS itb_cgltf)
target_include_directories(itb_cgltf SYSTEM PUBLIC "${ITB_THIRD_PARTY_DIR}/cgltf")
target_compile_features(itb_cgltf PRIVATE cxx_std_20)

# stb_image is header-only: one source of ours compiles it, into its own target. The stb repository has no release
# tags, so the submodule is pinned to one commit: the exception to the tag rule (the commit is the one the submodule
# records).
itb_require_submodule(stb/stb_image.h)
add_library(itb_stb STATIC "${ITB_THIRD_PARTY_DIR}/stb_image_implementation.cpp")
add_library(itb::stb ALIAS itb_stb)
target_include_directories(itb_stb SYSTEM PUBLIC "${ITB_THIRD_PARTY_DIR}/stb")
target_compile_features(itb_stb PRIVATE cxx_std_20)

# stb_truetype and stb_image_write are header-only too: the letters of the instruction pictures and their PNG files
# (P7.2). One source of ours compiles both, into its own target, so that only the instructions module links them.
itb_require_submodule(stb/stb_truetype.h)
itb_require_submodule(stb/stb_image_write.h)
add_library(itb_stb_drawing STATIC "${ITB_THIRD_PARTY_DIR}/stb_drawing_implementation.cpp")
add_library(itb::stb_drawing ALIAS itb_stb_drawing)
target_include_directories(itb_stb_drawing SYSTEM PUBLIC "${ITB_THIRD_PARTY_DIR}/stb")
target_compile_features(itb_stb_drawing PRIVATE cxx_std_20)

# zlib compresses the streams of the instruction PDF (P7.5). Only the deflate half is compiled, into our own target:
# libharu never inflates, and zlib's own CMake files would install and rename things.
itb_require_submodule(zlib/deflate.c)
add_library(
    itb_zlib
    STATIC
    "${ITB_THIRD_PARTY_DIR}/zlib/adler32.c"
    "${ITB_THIRD_PARTY_DIR}/zlib/crc32.c"
    "${ITB_THIRD_PARTY_DIR}/zlib/deflate.c"
    "${ITB_THIRD_PARTY_DIR}/zlib/trees.c"
    "${ITB_THIRD_PARTY_DIR}/zlib/zutil.c"
)
add_library(itb::zlib ALIAS itb_zlib)
target_include_directories(itb_zlib SYSTEM PUBLIC "${ITB_THIRD_PARTY_DIR}/zlib")
if(MSVC)
    target_compile_definitions(itb_zlib PRIVATE _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE)
endif()

# libharu writes the instruction PDF (P7.5): every source of its src folder, compiled into our own target with the
# fixed hpdf_config.h of third_party/libharu_config (zlib yes, libpng no) instead of its CMake files, which look for
# installed libraries.
itb_require_submodule(libharu/include/hpdf.h)
file(GLOB ITB_LIBHARU_SOURCES CONFIGURE_DEPENDS "${ITB_THIRD_PARTY_DIR}/libharu/src/*.c")
# Without libpng the whole of hpdf_image_png.c is compiled out; its empty object file makes ranlib warn on macOS.
list(FILTER ITB_LIBHARU_SOURCES EXCLUDE REGEX "hpdf_image_png\\.c$")
add_library(itb_haru STATIC ${ITB_LIBHARU_SOURCES})
add_library(itb::haru ALIAS itb_haru)
target_include_directories(
    itb_haru
    SYSTEM
    PUBLIC "${ITB_THIRD_PARTY_DIR}/libharu/include" "${ITB_THIRD_PARTY_DIR}/libharu_config"
)
target_link_libraries(itb_haru PRIVATE itb::zlib)
if(MSVC)
    target_compile_definitions(itb_haru PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_SECURE_NO_DEPRECATE)
else()
    target_link_libraries(itb_haru PRIVATE m)
    # libharu's own C code (a submodule we cannot edit) warns under Clang (-Wimplicit-enum-enum-cast in hpdf_pdfa.c);
    # the warnings are for our code.
    target_compile_options(itb_haru PRIVATE -w)
endif()

# nlohmann/json is header-only: the single header, without its CMake files.
itb_require_submodule(json/single_include/nlohmann/json.hpp)
add_library(itb_json INTERFACE)
add_library(itb::json ALIAS itb_json)
target_include_directories(itb_json SYSTEM INTERFACE "${ITB_THIRD_PARTY_DIR}/json/single_include")

# nanoflann is header-only: the k-d tree of the colour sampling (P4.1).
itb_require_submodule(nanoflann/include/nanoflann.hpp)
add_library(itb_nanoflann INTERFACE)
add_library(itb::nanoflann ALIAS itb_nanoflann)
target_include_directories(itb_nanoflann SYSTEM INTERFACE "${ITB_THIRD_PARTY_DIR}/nanoflann/include")

# CLI11 is header-only: the option parser of the command-line program `itb` (P8.1).
itb_require_submodule(CLI11/include/CLI/CLI.hpp)
add_library(itb_cli11 INTERFACE)
add_library(itb::cli11 ALIAS itb_cli11)
target_include_directories(itb_cli11 SYSTEM INTERFACE "${ITB_THIRD_PARTY_DIR}/CLI11/include")

if(NOT ITB_BUILD_TESTS)
    return()
endif()

# picosha2 is header-only: the sha256 of the full colour tables in the parity tests (and of the fingerprints, P8.2).
itb_require_submodule(picosha2/picosha2.h)
add_library(itb_picosha2 INTERFACE)
add_library(itb::picosha2 ALIAS itb_picosha2)
target_include_directories(itb_picosha2 SYSTEM INTERFACE "${ITB_THIRD_PARTY_DIR}/picosha2")

itb_require_submodule(googletest/CMakeLists.txt)

set(BUILD_GMOCK OFF CACHE BOOL "GoogleMock is not used" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "GoogleTest is not installed with our targets" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "Same MSVC runtime as our targets" FORCE)

# googletest 1.18 chooses its compiler flags by the compiler ID and knows "Clang" but not "AppleClang", so on macOS it
# reads five variables it never set and CMake warns about each. Setting them empty here (they are visible inside the
# subdirectory) is what googletest's own branch for an unknown compiler would leave, and silences the warnings.
if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    set(cxx_base_flags "")
    set(cxx_exception_flags "")
    set(cxx_no_exception_flags "")
    set(cxx_no_rtti_flags "")
    set(cxx_strict_flags "")
endif()

# CMake 4.5 reports directory-wide commands as errors under -Werror=dev, and googletest uses include_directories().
# Ignored while its files are read, and only then (PLAN.md 5.6): our own CMake files keep the check.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.5)
    cmake_diagnostic(PUSH)
    cmake_diagnostic(SET CMD_NON_TARGET_DIRECTIVE IGNORE)
endif()

add_subdirectory(
    "${ITB_THIRD_PARTY_DIR}/googletest"
    "${PROJECT_BINARY_DIR}/third_party/googletest"
    EXCLUDE_FROM_ALL
    SYSTEM
)

if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.5)
    cmake_diagnostic(POP)
endif()
