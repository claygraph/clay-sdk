include_guard(GLOBAL)

function(clay_add_project_plugin_native target)
    set(options)
    set(one_value_args PACKAGE_ID)
    set(multi_value_args SOURCES INCLUDE_DIRECTORIES)
    cmake_parse_arguments(CLAY_PLUGIN
        "${options}" "${one_value_args}" "${multi_value_args}" ${ARGN})

    if(NOT CLAY_PLUGIN_PACKAGE_ID OR NOT CLAY_PLUGIN_SOURCES)
        message(FATAL_ERROR
            "clay_add_project_plugin_native requires PACKAGE_ID and SOURCES")
    endif()

    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" clay_plugin_processor)
    if(clay_plugin_processor MATCHES "^(arm64|aarch64)$")
        set(clay_plugin_arch "arm64")
    elseif(clay_plugin_processor MATCHES "^(amd64|x86_64|x64)$")
        set(clay_plugin_arch "x64")
    else()
        message(FATAL_ERROR
            "Unsupported project plugin architecture: ${CMAKE_SYSTEM_PROCESSOR}")
    endif()

    if(WIN32)
        set(clay_plugin_os "windows")
    elseif(APPLE)
        set(clay_plugin_os "macos")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(clay_plugin_os "linux")
    else()
        message(FATAL_ERROR
            "Unsupported project plugin operating system: ${CMAKE_SYSTEM_NAME}")
    endif()

    string(REGEX REPLACE "[.-]" "_" clay_plugin_output_name
        "${CLAY_PLUGIN_PACKAGE_ID}")
    set(clay_plugin_output_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/Native/${clay_plugin_os}-${clay_plugin_arch}")

    add_library(${target} SHARED ${CLAY_PLUGIN_SOURCES})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE
        "${CLAYGRAPH_SDK}/include"
        ${CLAY_PLUGIN_INCLUDE_DIRECTORIES})
    set_target_properties(${target} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${clay_plugin_output_name}"
        RUNTIME_OUTPUT_DIRECTORY "${clay_plugin_output_directory}"
        LIBRARY_OUTPUT_DIRECTORY "${clay_plugin_output_directory}")
    foreach(configuration IN ITEMS Debug Release RelWithDebInfo MinSizeRel)
        string(TOUPPER "${configuration}" configuration_upper)
        set_target_properties(${target} PROPERTIES
            "RUNTIME_OUTPUT_DIRECTORY_${configuration_upper}"
                "${clay_plugin_output_directory}"
            "LIBRARY_OUTPUT_DIRECTORY_${configuration_upper}"
                "${clay_plugin_output_directory}")
    endforeach()
endfunction()
