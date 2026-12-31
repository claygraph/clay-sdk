cmake_minimum_required(VERSION 3.20)
project(AcmeRigSolver LANGUAGES CXX)

if(NOT CLAYGRAPH_SDK)
    message(FATAL_ERROR "Configure with -DCLAYGRAPH_SDK=<Clay Graph sdk folder>")
endif()

include("${CLAYGRAPH_SDK}/cmake/ClayExtension.cmake")

clay_add_extension(acme_rig_solver
    PACKAGE_ID acme.rig-solver
    SOURCES
        Native/src/extension.cpp)
