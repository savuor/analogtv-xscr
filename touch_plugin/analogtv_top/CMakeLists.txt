# Analog TV TOP: wraps the analogtv_core engine (src/) for TouchDesigner
project(AnalogTVTOP CXX)

# SDK headers are copied to the parent folder (touch_plugin/); analogtv_core comes from the root CMakeLists.txt
include_directories("${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(AnalogTVTOP SHARED
	AnalogTVTOP.h
	AnalogTVTOP.cpp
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

install(TARGETS AnalogTVTOP RUNTIME DESTINATION "${TD_USER_PLUGIN_PATH}")
