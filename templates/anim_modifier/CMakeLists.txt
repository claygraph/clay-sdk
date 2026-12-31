cmake_minimum_required(VERSION 3.20)
project(AcmeAnimModifier LANGUAGES CXX)

if(NOT CLAYGRAPH_SDK)
    message(FATAL_ERROR "Configure with -DCLAYGRAPH_SDK=<Clay Graph sdk folder>")
endif()

include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")

clay_add_extension(acme_anim_modifier
    PACKAGE_ID acme.anim-modifier
    SOURCES
        Native/src/extension.cpp)
