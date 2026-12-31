cmake_minimum_required(VERSION 3.20)
project(acme_render_aov LANGUAGES CXX)

if(NOT CLAYGRAPH_SDK)
    message(FATAL_ERROR "Configure with -DCLAYGRAPH_SDK=<Clay Graph sdk folder>")
endif()

include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")

clay_add_extension(acme_render_aov
    PACKAGE_ID acme.render-aov
    SOURCES
        Native/src/extension.cpp
    SHADERS
        Shaders/post.comp
)
