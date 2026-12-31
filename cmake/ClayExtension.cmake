include_guard(GLOBAL)

option(CLAY_EXT_ENABLE_PCH "Precompile clay_ext/clay_ext.hpp" ON)
set(CLAY_EXT_SHARED_PCH_TARGET "" CACHE STRING
    "Optional CMake target whose clay_ext.hpp PCH is reused across extension targets via REUSE_FROM")

# ClayExtension.cmake — Zero-link C++20 & optional SPIR-V shader helper for
# Clay Graph Host ABI 1.0 native extensions.
#
# Usage:
#   include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")
#   clay_add_extension(my_ext
#       PACKAGE_ID acme.my-ext
#       SOURCES Native/src/extension.cpp
#       SHADERS Shaders/wave.comp
#       [OUTPUT_DIR <native-output-dir>]
#       [SHADER_OUTPUT_DIR <compiled-spv-output-dir>]
#       [SKIP_PCH])

function(clay_add_extension target)
    set(options SKIP_PCH)
    set(one_value_args PACKAGE_ID OUTPUT_DIR SHADER_OUTPUT_DIR)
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
    if(MSVC)
        target_compile_options(${target} PRIVATE /MP /FS)
    endif()
    target_include_directories(${target} PRIVATE
        "${CLAYGRAPH_SDK}/include"
        ${CLAY_EXT_INCLUDE_DIRECTORIES})

    if(CLAY_EXT_ENABLE_PCH AND NOT CLAY_EXT_SKIP_PCH
       AND EXISTS "${CLAYGRAPH_SDK}/include/clay_ext/clay_ext.hpp")
        if(CLAY_EXT_SHARED_PCH_TARGET
           AND TARGET "${CLAY_EXT_SHARED_PCH_TARGET}"
           AND NOT "${target}" STREQUAL "${CLAY_EXT_SHARED_PCH_TARGET}")
            target_precompile_headers(${target} REUSE_FROM "${CLAY_EXT_SHARED_PCH_TARGET}")
        else()
            target_precompile_headers(${target} PRIVATE
                "${CLAYGRAPH_SDK}/include/clay_ext/clay_ext.hpp")
        endif()
    endif()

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
        if(CLAY_EXT_SHADER_OUTPUT_DIR)
            set(_clay_shader_output_dir "${CLAY_EXT_SHADER_OUTPUT_DIR}")
        else()
            set(_clay_shader_output_dir "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/compiled")
        endif()

        set(_clay_shader_include_args "-I" "${CLAYGRAPH_SDK}/shaders")
        set(_clay_glslang_include_args "-I${CLAYGRAPH_SDK}/shaders")
        foreach(_inc IN LISTS CLAY_EXT_SHADER_INCLUDE_DIRECTORIES)
            list(APPEND _clay_shader_include_args "-I" "${_inc}")
            list(APPEND _clay_glslang_include_args "-I${_inc}")
        endforeach()

        file(GLOB _clay_sdk_shader_headers
            "${CLAYGRAPH_SDK}/shaders/*.glsl"
            "${CLAYGRAPH_SDK}/shaders/*.h")

        foreach(_shader_rel IN LISTS CLAY_EXT_SHADERS)
            if(IS_ABSOLUTE "${_shader_rel}")
                set(_shader_src "${_shader_rel}")
            else()
                set(_shader_src "${CMAKE_CURRENT_SOURCE_DIR}/${_shader_rel}")
            endif()
            get_filename_component(_shader_src_dir "${_shader_src}" DIRECTORY)
            get_filename_component(_shader_name "${_shader_src}" NAME)
            set(_shader_out "${_clay_shader_output_dir}/${_shader_name}.spv")
            get_filename_component(_shader_out_dir "${_shader_out}" DIRECTORY)

            file(GLOB _clay_local_shader_headers
                "${_shader_src_dir}/*.glsl"
                "${_shader_src_dir}/*.h")
            set(_clay_shader_deps "${_shader_src}" ${_clay_sdk_shader_headers} ${_clay_local_shader_headers})
            list(REMOVE_DUPLICATES _clay_shader_deps)

            if(DEFINED CLAYGRAPH_CLI AND EXISTS "${CLAYGRAPH_CLI}")
                add_custom_command(
                    OUTPUT "${_shader_out}"
                    COMMAND ${CMAKE_COMMAND} -E make_directory "${_shader_out_dir}"
                    COMMAND "${CLAYGRAPH_CLI}" ext compile-shader
                        "${_shader_src}" -o "${_shader_out}" ${_clay_shader_include_args}
                    DEPENDS ${_clay_shader_deps}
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
                    COMMAND "${_clay_glslang}" -V --target-env vulkan1.3
                        "-I${_shader_src_dir}" ${_clay_glslang_include_args}
                        -o "${_shader_out}" "${_shader_src}"
                    DEPENDS ${_clay_shader_deps}
                    COMMENT "Compiling SPIR-V shader ${_shader_name}"
                    VERBATIM)
            endif()
            list(APPEND _clay_shader_outputs "${_shader_out}")
        endforeach()

        add_custom_target("${target}_shaders" ALL DEPENDS ${_clay_shader_outputs})
        add_dependencies(${target} "${target}_shaders")
    endif()
endfunction()
