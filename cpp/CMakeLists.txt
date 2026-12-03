cmake_minimum_required(VERSION 3.28)

project(itb VERSION 0.1.0 DESCRIPTION "image-to-bricks: 3D model to brick build" LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
    option(ITB_BUILD_TESTS "Build the unit tests (needs the googletest submodule)" ON)
else()
    option(ITB_BUILD_TESTS "Build the unit tests (needs the googletest submodule)" OFF)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ItbCompilerWarnings)
include(ItbFloatingPoint)
include(ItbStaticAnalysis)
include(ItbModule)

add_subdirectory(src)

if(ITB_BUILD_TESTS)
    include(CTest)
    include(ItbThirdParty)
    add_subdirectory(tests)
endif()
