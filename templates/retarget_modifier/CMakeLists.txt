cmake_minimum_required(VERSION 3.20)
project(AcmeRetargetModifier LANGUAGES CXX)

if(NOT CLAYGRAPH_SDK)
    message(FATAL_ERROR "Configure with -DCLAYGRAPH_SDK=<Clay Graph sdk folder>")
endif()

include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")

clay_add_extension(acme_retarget_modifier
    PACKAGE_ID acme.retarget-modifier
    SOURCES
        Native/src/extension.cpp)
