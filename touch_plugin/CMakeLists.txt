cmake_minimum_required(VERSION 3.24)

project(BlueRectTOP)

# Find TouchDesigner SDK
find_package(TouchDesignerAPI REQUIRED)

# Create the plugin library
add_library(BlueRectTOP SHARED
	BlueRectTOP.h
	BlueRectTOP.cpp
)

# Link against TouchDesigner API
target_link_libraries(BlueRectTOP PRIVATE TouchDesignerAPI::TOP)

# Set output directory
set_target_properties(BlueRectTOP PROPERTIES
	PREFIX ""
	SUFFIX ".dll"
	LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Platform-specific settings
if(MSVC)
	target_compile_options(BlueRectTOP PRIVATE /W4)
endif()

