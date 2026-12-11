cmake_minimum_required(VERSION 3.24)

project(BlueRectTOP)

# Set TouchDesigner SDK path (passed from build.bat)
if(DEFINED TD_INSTALLATION_PATH)
	message(STATUS "Using TouchDesigner from: ${TD_INSTALLATION_PATH}")
else()
	# Default path
	set(TD_INSTALLATION_PATH "C:/Program Files/Derivative/TouchDesigner")
	message(STATUS "Using default TouchDesigner path: ${TD_INSTALLATION_PATH}")
endif()

# Add current directory for SDK headers (we have copies of the needed headers)
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")

# Add TouchDesigner SDK include directory as fallback for OP_Common types
include_directories("${TD_INSTALLATION_PATH}/Samples/CPlusPlus/CPUMemoryTOP")

# Create the plugin library
add_library(BlueRectTOP SHARED
	BlueRectTOP.h
	BlueRectTOP.cpp
	TOP_CPlusPlusBase.h
	CPlusPlus_Common.h
	BitMaskFlags.h
)

# Set output directory
set_target_properties(BlueRectTOP PROPERTIES
	PREFIX ""
	SUFFIX ".dll"
	LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Platform-specific settings
if(MSVC)
	target_compile_options(BlueRectTOP PRIVATE /W4)
	target_compile_definitions(BlueRectTOP PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()



