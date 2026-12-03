# Adds the third_party/ submodules as SYSTEM directories: their headers never raise our warnings and their targets
# get none of our flags.
include_guard(GLOBAL)

set(ITB_THIRD_PARTY_DIR "${PROJECT_SOURCE_DIR}/third_party")

if(NOT EXISTS "${ITB_THIRD_PARTY_DIR}/googletest/CMakeLists.txt")
    message(FATAL_ERROR "cpp/third_party/googletest is empty: run 'git submodule update --init --recursive'")
endif()

set(BUILD_GMOCK OFF CACHE BOOL "GoogleMock is not used" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "GoogleTest is not installed with our targets" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "Same MSVC runtime as our targets" FORCE)

add_subdirectory(
    "${ITB_THIRD_PARTY_DIR}/googletest"
    "${PROJECT_BINARY_DIR}/third_party/googletest"
    EXCLUDE_FROM_ALL
    SYSTEM
)
