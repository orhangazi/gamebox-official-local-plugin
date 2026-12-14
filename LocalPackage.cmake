function(local_package package)
    set(src "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    add_executable(LocalStorePlugin "${src}/main.cpp")
    target_link_libraries(LocalStorePlugin PRIVATE Qt6::Core ole32 shell32 uuid)
    target_compile_options(LocalStorePlugin PRIVATE /utf-8)
    target_compile_definitions(LocalStorePlugin PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_compile_features(LocalStorePlugin PRIVATE cxx_std_17)
    set_target_properties(LocalStorePlugin PROPERTIES OUTPUT_NAME plugin RUNTIME_OUTPUT_DIRECTORY "${package}")
    add_custom_target(LocalPackage ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${src}/manifest.json" "${package}/manifest.json"
        DEPENDS LocalStorePlugin VERBATIM)
endfunction()

function(local_distribution package destination)
    set(src "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    install(TARGETS LocalStorePlugin RUNTIME DESTINATION "${destination}")
    install(FILES "${src}/manifest.json" DESTINATION "${destination}")
endfunction()
