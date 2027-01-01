cmake_minimum_required(VERSION 3.28)

project(itb VERSION 0.1.0 DESCRIPTION "image-to-bricks: 3D model to brick build" LANGUAGES C CXX)

if(PROJECT_IS_TOP_LEVEL)
    option(ITB_BUILD_TESTS "Build the unit tests (needs the googletest submodule)" ON)
else()
    option(ITB_BUILD_TESTS "Build the unit tests (needs the googletest submodule)" OFF)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Position-independent code everywhere: the shared library of the C interface (apps/capi) links the static modules.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ItbModule)
include(ItbThirdParty)

# The repository folder, and the font of the instruction pictures that `itb` and the tests draw text with. Android
# builds name the font folder on the device instead (CMakePresets.json), where cpp/tools/run_android_tests.py copies it.
cmake_path(GET PROJECT_SOURCE_DIR PARENT_PATH ITB_REPOSITORY_DIR)
set(ITB_FONT_DIR "${ITB_REPOSITORY_DIR}/assets/fonts" CACHE PATH "Folder of the font file the pictures are drawn with")

add_subdirectory(src)
add_subdirectory(apps/itb)
add_subdirectory(apps/capi)

if(ITB_BUILD_TESTS)
    include(CTest)
    add_subdirectory(tests)
    itb_add_coverage_report()
endif()
