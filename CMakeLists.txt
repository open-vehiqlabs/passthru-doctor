cmake_minimum_required(VERSION 3.24)

project(passthrudoctor VERSION 1.0.1 DESCRIPTION "PassThru Doctor, for SAE J2534 pass-thru devices" LANGUAGES CXX RC)

if(NOT WIN32)
	message(FATAL_ERROR "PassThru Doctor is a Windows program.")
endif()

option(PASSTHRUDOCTOR_TESTS "Build the tests and the fake drivers they use" ON)
set(PASSTHRUDOCTOR_PEER_DIR "" CACHE PATH "Build directory of the other architecture, for the tests that cross bitness")

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "")

include(cmake/strictWarnings.cmake)

add_library(passthrudoctor_platform INTERFACE)
target_compile_definitions(passthrudoctor_platform INTERFACE UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_compile_options(passthrudoctor_platform INTERFACE /guard:cf /Brepro)
target_link_options(passthrudoctor_platform INTERFACE /Brepro /guard:cf /INCREMENTAL:NO /DYNAMICBASE /NXCOMPAT)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
	target_link_options(passthrudoctor_platform INTERFACE /CETCOMPAT /HIGHENTROPYVA)
endif()

add_library(passthrudoctor_hardening INTERFACE)
target_link_libraries(passthrudoctor_hardening INTERFACE passthrudoctor_platform)
if(NOT PROJECT_SANITIZE)
	target_link_options(passthrudoctor_hardening INTERFACE /DEPENDENTLOADFLAG:0x800)
endif()

add_subdirectory(src/vehiqlabs/passthrudoctor)
add_subdirectory(apps/passthru-doctor)

if(PASSTHRUDOCTOR_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()
