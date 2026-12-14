include_guard(GLOBAL)

# ClayExtension.cmake — Zero-link C++20 & optional SPIR-V shader helper for
# Clay Graph v2 native extensions (MIT License).
#
# Usage:
#   include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")
#   clay_add_extension(my_ext
#       PACKAGE_ID acme.my-ext
#       SOURCES Native/src/extension.cpp
#       SHADERS Shaders/wave.comp)

function(clay_add_extension target)
    set(options)
    set(one_value_args PACKAGE_ID OUTPUT_DIR)
    set(multi_value_args SOURCES INCLUDE_DIRECTORIES SHADERS SHADER_INCLUDE_DIRECTORIES)
    cmake_parse_arguments(CLAY_EXT
        "${options}" "${one_value_args}" "${multi_value_args}" ${ARGN})

    if(NOT CLAY_EXT_PACKAGE_ID OR NOT CLAY_EXT_SOURCES)
        message(FATAL_ERROR
            "clay_add_extension requires PACKAGE_ID and SOURCES")
    endif()

    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" clay_ext_processor)
    if(clay_ext_processor MATCHES "^(arm64|aarch64)$")
        set(clay_ext_arch "arm64")
    elseif(clay_ext_processor MATCHES "^(amd64|x86_64|x64)$")
        set(clay_ext_arch "x64")
    else()
        message(FATAL_ERROR
            "Unsupported extension architecture: ${CMAKE_SYSTEM_PROCESSOR}")
    endif()

    if(WIN32)
        set(clay_ext_os "windows")
    elseif(APPLE)
        set(clay_ext_os "macos")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(clay_ext_os "linux")
    else()
        message(FATAL_ERROR
            "Unsupported extension operating system: ${CMAKE_SYSTEM_NAME}")
    endif()

    string(REGEX REPLACE "[.-]" "_" clay_ext_output_name "${CLAY_EXT_PACKAGE_ID}")
    if(CLAY_EXT_OUTPUT_DIR)
        set(clay_ext_output_directory "${CLAY_EXT_OUTPUT_DIR}")
    else()
        set(clay_ext_output_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/Native/${clay_ext_os}-${clay_ext_arch}")
    endif()

    add_library(${target} SHARED ${CLAY_EXT_SOURCES})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE
        "${CLAYGRAPH_SDK}/include"
        ${CLAY_EXT_INCLUDE_DIRECTORIES})

    set_target_properties(${target} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${clay_ext_output_name}"
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        RUNTIME_OUTPUT_DIRECTORY "${clay_ext_output_directory}"
        LIBRARY_OUTPUT_DIRECTORY "${clay_ext_output_directory}")

    foreach(configuration IN ITEMS Debug Release RelWithDebInfo MinSizeRel)
        string(TOUPPER "${configuration}" configuration_upper)
        set_target_properties(${target} PROPERTIES
            "RUNTIME_OUTPUT_DIRECTORY_${configuration_upper}" "${clay_ext_output_directory}"
            "LIBRARY_OUTPUT_DIRECTORY_${configuration_upper}" "${clay_ext_output_directory}")
    endforeach()

    if(CLAY_EXT_SHADERS)
        set(_clay_shader_outputs)
        set(_clay_shader_include_args "-I" "${CLAYGRAPH_SDK}/shaders")
        set(_clay_glslang_include_args "-I${CLAYGRAPH_SDK}/shaders")
        foreach(_inc IN LISTS CLAY_EXT_SHADER_INCLUDE_DIRECTORIES)
            list(APPEND _clay_shader_include_args "-I" "${_inc}")
            list(APPEND _clay_glslang_include_args "-I${_inc}")
        endforeach()

        foreach(_shader_rel IN LISTS CLAY_EXT_SHADERS)
            if(IS_ABSOLUTE "${_shader_rel}")
                set(_shader_src "${_shader_rel}")
            else()
                set(_shader_src "${CMAKE_CURRENT_SOURCE_DIR}/${_shader_rel}")
            endif()
            get_filename_component(_shader_src_dir "${_shader_src}" DIRECTORY)
            get_filename_component(_shader_name "${_shader_src}" NAME)
            set(_shader_out "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/compiled/${_shader_name}.spv")
            get_filename_component(_shader_out_dir "${_shader_out}" DIRECTORY)

            if(DEFINED CLAYGRAPH_CLI AND EXISTS "${CLAYGRAPH_CLI}")
                add_custom_command(
                    OUTPUT "${_shader_out}"
                    COMMAND ${CMAKE_COMMAND} -E make_directory "${_shader_out_dir}"
                    COMMAND "${CLAYGRAPH_CLI}" ext compile-shader
                        "${_shader_src}" -o "${_shader_out}" ${_clay_shader_include_args}
                    DEPENDS "${_shader_src}"
                    COMMENT "Compiling SPIR-V shader ${_shader_name}"
                    VERBATIM)
            else()
                find_program(_clay_glslang NAMES glslangValidator glslang)
                if(NOT _clay_glslang)
                    message(FATAL_ERROR
                        "Shader compilation requires -DCLAYGRAPH_CLI=<path/to/ClayGraph> or glslangValidator on PATH.")
                endif()
                add_custom_command(
                    OUTPUT "${_shader_out}"
                    COMMAND ${CMAKE_COMMAND} -E make_directory "${_shader_out_dir}"
                    COMMAND "${_clay_glslang}" -V --target-env vulkan1.2
                        "-I${_shader_src_dir}" ${_clay_glslang_include_args}
                        -o "${_shader_out}" "${_shader_src}"
                    DEPENDS "${_shader_src}"
                    COMMENT "Compiling SPIR-V shader ${_shader_name}"
                    VERBATIM)
            endif()
            list(APPEND _clay_shader_outputs "${_shader_out}")
        endforeach()

        add_custom_target("${target}_shaders" ALL DEPENDS ${_clay_shader_outputs})
        add_dependencies(${target} "${target}_shaders")
    endif()
endfunction()
