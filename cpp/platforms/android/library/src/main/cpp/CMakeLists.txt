# The native library of the Android library module: the C++ build of image-to-bricks (cpp/) and the JNI file.
cmake_minimum_required(VERSION 3.28)
project(itb_android LANGUAGES C CXX)

# cpp/platforms/android/library/src/main/cpp -> the folder cpp/ six levels up.
cmake_path(SET ITB_CPP_DIR NORMALIZE "${CMAKE_CURRENT_LIST_DIR}/../../../../../..")

# Not the whole program: only what the library links is built.
add_subdirectory("${ITB_CPP_DIR}" itb EXCLUDE_FROM_ALL)

add_library(itb_android SHARED itb_jni.cpp)
target_compile_features(itb_android PRIVATE cxx_std_20)
target_link_libraries(itb_android PRIVATE itb::capi)
