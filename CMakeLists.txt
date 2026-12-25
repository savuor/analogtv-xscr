cmake_minimum_required(VERSION 3.5)

project(analogtv-xscr C CXX)

# set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pedantic -Wpedantic -pedantic-errors -Wall -Wno-overlength-strings \
#                                         -Werror -Wextra -Wcast-align -Wcast-qual -Wfloat-equal -Wredundant-decls \
#                                         -Wformat=2 -Wlogical-op -Wmissing-include-dirs -Wpointer-arith \
#                                         -Wsequence-point -Wshadow -Wswitch -Wundef -Wunreachable-code \
#                                         -Wunused-but-set-parameter -Wwrite-strings -std=c++17")

if(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /std:c++17 /Zc:__cplusplus /permissive-")
    # Always set NDEBUG for release builds (removes asserts, debug code)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -DNDEBUG" CACHE STRING "MSVC C++ flags (Release)" FORCE)
    # Visual Studio optimizations
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2 /Ob2 /GL")
    set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /LTCG")
    set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} /LTCG")
    # Enable inline function expansion and intrinsics
    string(APPEND CMAKE_CXX_FLAGS_RELEASE " /GF /Gy /W4")
else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pedantic -Wall -Wno-overlength-strings -Wshadow -std=c++17")
    # GCC/Clang optimizations
    set(_lto_flag "-flto")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_CXX_COMPILER_VERSION VERSION_LESS 10)
        set(_lto_flag "-flto=auto")
    endif()
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} ${CMAKE_CXX_FLAGS} -O3 ${_lto_flag}")
    set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} ${_lto_flag}")
endif()

find_package(OpenCV)
find_package(Threads REQUIRED)

find_package(Qt6 COMPONENTS Core Widgets QUIET)
if(Qt6_FOUND)
    message(STATUS "Found Qt6: ${Qt6Core_VERSION}")
    set(QT_LIBRARIES Qt6::Core Qt6::Widgets)
    set(QT_INCLUDE_DIRS ${Qt6Core_INCLUDE_DIRS} ${Qt6Widgets_INCLUDE_DIRS})
else()
    find_package(Qt5 REQUIRED COMPONENTS Core Widgets)
    message(STATUS "Found Qt5: ${Qt5Core_VERSION}")
    set(QT_LIBRARIES Qt5::Core Qt5::Widgets)
    set(QT_INCLUDE_DIRS ${Qt5Core_INCLUDE_DIRS} ${Qt5Widgets_INCLUDE_DIRS})
endif()

find_package(nlohmann_json REQUIRED)

set(CMAKE_AUTOMOC ON)

#qt_standard_project_setup()

include_directories(
    "./src"
    ${OpenCV_INCLUDE_DIRS}
    ${QT_INCLUDE_DIRS}
)

# Analog TV engine shared by the CLI, the GUI and the TouchDesigner plugin
add_library(analogtv_core STATIC
    "./src/source.cpp"
    "./src/video_source.cpp"
    "./src/output.cpp"
    "./src/analogtv.cpp"
    "./src/analogtv_input.cpp"
    "./src/utils.cpp"
)

target_include_directories(analogtv_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src" ${OpenCV_INCLUDE_DIRS})
target_link_libraries(analogtv_core PUBLIC ${OpenCV_LIBS} nlohmann_json::nlohmann_json Threads::Threads)

add_executable(analogtv-cli
    "./src/analogtv-cli.cpp"
    "./src/control.cpp"
    "./src/random_control.cpp"
    "./src/recorded_control.cpp"
)

target_link_libraries(analogtv-cli PRIVATE analogtv_core)

add_executable(analogtv-gui
    "./src/analogtv-gui.cpp"
    "./src/json_settings.cpp"
    "./src/control_window.cpp"
    "./src/qt_output.cpp"
)

target_link_libraries(analogtv-gui PRIVATE analogtv_core ${QT_LIBRARIES})

add_executable(inter-test "./src/inter_test.cpp")
target_link_libraries(inter-test PRIVATE ${OpenCV_LIBS})

include(CTest)
if(BUILD_TESTING)
    add_test(NAME interpolation COMMAND inter-test --check)
endif()

# TouchDesigner plugin: built only if the TouchDesigner SDK is found, otherwise skipped (e.g. on Linux)
if(WIN32)
    set(_td_default_install_path "C:/Program Files/Derivative/TouchDesigner")
    set(_td_default_plugin_path "$ENV{USERPROFILE}/Documents/Derivative/Plugins")
endif()
set(TD_INSTALLATION_PATH "${_td_default_install_path}" CACHE PATH "TouchDesigner installation directory")
set(TD_USER_PLUGIN_PATH "${_td_default_plugin_path}" CACHE PATH "TouchDesigner user plugins directory (plugin is installed here)")

if(EXISTS "${TD_INSTALLATION_PATH}/Samples/CPlusPlus/CPUMemoryTOP")
    message(STATUS "TouchDesigner found at ${TD_INSTALLATION_PATH}, TouchDesigner plugins will be built")
    add_subdirectory(touch_plugin)
else()
    message(STATUS "TouchDesigner not found (TD_INSTALLATION_PATH='${TD_INSTALLATION_PATH}'), skipping TouchDesigner plugins")
endif()
