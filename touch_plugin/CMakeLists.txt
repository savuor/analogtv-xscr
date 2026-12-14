# Analog TV TOP plugin for TouchDesigner: wraps the analogtv_core engine (src/).
# TD_INSTALLATION_PATH and TD_USER_PLUGIN_PATH are set in the root CMakeLists.txt.
project(AnalogTVTOP CXX)

# SDK headers (TOP_CPlusPlusBase.h, CPlusPlus_Common.h, BitMaskFlags.h) live in this folder
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")

# TouchDesigner SDK include directory as fallback for OP_Common types
include_directories("${TD_INSTALLATION_PATH}/Samples/CPlusPlus/CPUMemoryTOP")

add_library(AnalogTVTOP SHARED
	AnalogTVTOP.h
	AnalogTVTOP.cpp
	TOP_CPlusPlusBase.h
	CPlusPlus_Common.h
	BitMaskFlags.h
)

set_target_properties(AnalogTVTOP PROPERTIES
	PREFIX ""
	SUFFIX ".dll"
	LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

target_link_libraries(AnalogTVTOP PRIVATE analogtv_core)

if(MSVC)
	target_compile_definitions(AnalogTVTOP PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# "cmake --install" copies the plugin DLL to the TouchDesigner user plugins folder
install(TARGETS AnalogTVTOP RUNTIME DESTINATION "${TD_USER_PLUGIN_PATH}")



