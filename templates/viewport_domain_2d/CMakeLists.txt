cmake_minimum_required(VERSION 3.20)
project(AcmeViewportDomain2D LANGUAGES CXX)

if(NOT CLAYGRAPH_SDK)
    message(FATAL_ERROR "Configure with -DCLAYGRAPH_SDK=<Clay Graph sdk folder>")
endif()
include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")

clay_add_extension(acme_viewport_domain_2d
    PACKAGE_ID acme.viewport-domain-2d
    SOURCES Native/src/extension.cpp)
