cmake_minimum_required(VERSION 3.20)
project(acme_livelink_worker LANGUAGES CXX)

if(NOT CLAYGRAPH_SDK)
    message(FATAL_ERROR "Configure with -DCLAYGRAPH_SDK=<Clay Graph sdk folder>")
endif()

include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")

clay_add_extension(acme_livelink_worker
    PACKAGE_ID acme.livelink-worker
    SOURCES
        Native/src/extension.cpp
)
