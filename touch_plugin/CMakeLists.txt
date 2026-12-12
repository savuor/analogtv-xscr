# Added from the root CMakeLists.txt, which sets TD_INSTALLATION_PATH and TD_USER_PLUGIN_PATH
project(BlueRectTOP CXX)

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

# "cmake --install" copies the plugin DLL to the TouchDesigner user plugins folder
install(TARGETS BlueRectTOP RUNTIME DESTINATION "${TD_USER_PLUGIN_PATH}")



