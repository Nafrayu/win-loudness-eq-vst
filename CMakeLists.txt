cmake_minimum_required(VERSION 3.16)
project(win_loudness_eq_vst LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(VSTSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../vstsdk2.4"
    CACHE PATH "Path to the VST 2.4 SDK")
set(VSTSDK_SRC "${VSTSDK_DIR}/public.sdk/source/vst2.x")

if(NOT EXISTS "${VSTSDK_DIR}/pluginterfaces/vst2.x/aeffect.h")
	message(FATAL_ERROR "VST2 SDK not found at ${VSTSDK_DIR}")
endif()

add_library(win-loudness-eq MODULE
	src/loudness_eq.cpp
	src/leq.c
	${VSTSDK_SRC}/audioeffect.cpp
	${VSTSDK_SRC}/audioeffectx.cpp
	${VSTSDK_SRC}/vstplugmain.cpp
	src/loudness_eq.def
)

target_include_directories(win-loudness-eq PRIVATE
	src
	${VSTSDK_DIR}
	${VSTSDK_SRC}
)

target_compile_definitions(win-loudness-eq PRIVATE
	WIN32
	_CRT_SECURE_NO_WARNINGS
)

if(MSVC)
	target_compile_options(win-loudness-eq PRIVATE /O2 /fp:precise /EHsc)
endif()

set_target_properties(win-loudness-eq PROPERTIES
	PREFIX ""
	OUTPUT_NAME "win-loudness-eq"
)
