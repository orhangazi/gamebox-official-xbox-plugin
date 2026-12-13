function(xbox_package package)
    set(src "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    add_executable(XboxStorePlugin "${src}/main.cpp")
    target_link_libraries(XboxStorePlugin PRIVATE Qt6::Core Qt6::Network windowsapp)
    target_compile_features(XboxStorePlugin PRIVATE cxx_std_20)
    set_target_properties(XboxStorePlugin PROPERTIES OUTPUT_NAME plugin RUNTIME_OUTPUT_DIRECTORY "${package}")
    add_custom_target(XboxPackage ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${src}/manifest.json" "${package}/manifest.json"
        DEPENDS XboxStorePlugin VERBATIM)
endfunction()

function(xbox_distribution package destination)
    set(src "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    install(TARGETS XboxStorePlugin RUNTIME DESTINATION "${destination}")
    install(FILES "${src}/manifest.json" DESTINATION "${destination}")
endfunction()
