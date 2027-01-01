# The C interface (itb_capi.h). Its code is a module of its own, so that the tests run it on every platform; the
# shared library is for programs that load it at run time (Python's ctypes), on the desktop only.
set(ITB_CAPI_SOURCES build_report.cpp itb_capi.cpp option_arguments.cpp)
set(ITB_CAPI_DEPENDS
    itb::cli
    itb::pipeline
    itb::instructions
    itb::base
    itb::colours
    itb::packing
    itb::analysis
    itb::mesh
    itb::numeric
    itb::core
    itb::json
)
itb_add_module(capi SOURCES ${ITB_CAPI_SOURCES} DEPENDS ${ITB_CAPI_DEPENDS})

if(NOT ANDROID AND NOT IOS)
    add_library(itb_capi_shared SHARED ${ITB_CAPI_SOURCES})
    # The library file is itb_capi.dll / libitb_capi.so (the name Python looks for). On Windows the DLL also has an import
    # library, which would be itb_capi.lib: the file name of the static module itb::capi in the same folder, so that one
    # overwrites the other and the tests that link the module lose its functions (LNK2019). Its own name for it.
    set_target_properties(itb_capi_shared PROPERTIES OUTPUT_NAME itb_capi ARCHIVE_OUTPUT_NAME itb_capi_import)
    target_compile_definitions(itb_capi_shared PRIVATE ITB_CAPI_SHARED)
    target_include_directories(itb_capi_shared PRIVATE "${PROJECT_SOURCE_DIR}/include")
    target_compile_features(itb_capi_shared PRIVATE cxx_std_20)
    target_link_libraries(itb_capi_shared PRIVATE ${ITB_CAPI_DEPENDS})
    itb_apply_target_rules(itb_capi_shared)
endif()

if(IOS)
    # One static library with the C interface and everything it links, for the XCFramework of the Swift package
    # (cpp/platforms/ios): a Swift package can link one binary, not the forty static modules. Build it with
    # `--target itb_capi_bundle`.
    itb_linked_targets(bundle_targets itb::capi)
    set(bundle_libraries "")
    set(bundle_static_targets "")
    foreach(bundle_target IN LISTS bundle_targets)
        get_target_property(bundle_target_type ${bundle_target} TYPE)
        if(bundle_target_type STREQUAL "STATIC_LIBRARY")
            list(APPEND bundle_static_targets ${bundle_target})
            list(APPEND bundle_libraries "$<TARGET_FILE:${bundle_target}>")
        endif()
    endforeach()
    add_custom_target(
        itb_capi_bundle
        COMMAND xcrun libtool -static -o "$<TARGET_FILE_DIR:itb_capi>/libitb_capi_bundle.a" ${bundle_libraries}
        COMMENT "Merging the static libraries of the C interface into libitb_capi_bundle.a"
        COMMAND_EXPAND_LISTS
        VERBATIM
    )
    add_dependencies(itb_capi_bundle ${bundle_static_targets})
endif()
