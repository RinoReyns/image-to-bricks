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

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ItbModule)
include(ItbThirdParty)

add_subdirectory(src)
add_subdirectory(apps/itb)

if(ITB_BUILD_TESTS)
    include(CTest)
    add_subdirectory(tests)
    itb_add_coverage_report()
endif()
