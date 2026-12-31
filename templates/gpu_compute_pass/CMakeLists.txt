cmake_minimum_required(VERSION 3.20)
project(AcmeGpuComputePass LANGUAGES CXX)

if(NOT CLAYGRAPH_SDK)
    message(FATAL_ERROR "Configure with -DCLAYGRAPH_SDK=<Clay Graph sdk folder>")
endif()
include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")

clay_add_extension(acme_gpu_compute_pass
    PACKAGE_ID acme.gpu-compute-pass
    SOURCES Native/src/extension.cpp
    SHADERS Shaders/pass.comp)
