cmake_minimum_required(VERSION 3.22)
project(OmaMotion VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

find_program(MOLD_PROGRAM mold)
if(MOLD_PROGRAM)
    add_link_options(-fuse-ld=mold)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Gui Svg Network Concurrent Test)

file(GLOB omamotion_sources CONFIGURE_DEPENDS
    src/*.cpp
    src/*.hpp
)
list(REMOVE_ITEM omamotion_sources ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(omamotion_core STATIC ${omamotion_sources})
target_include_directories(omamotion_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(omamotion_core PUBLIC -Wall -Wextra -O2)
target_link_libraries(omamotion_core PUBLIC
    Qt6::Widgets
    Qt6::Gui
    Qt6::Svg
    Qt6::Network
    Qt6::Concurrent
)

add_executable(omamotion src/main.cpp assets/resources.qrc)
target_link_libraries(omamotion PRIVATE omamotion_core)

enable_testing()
add_executable(omamotion_tests tests/omamotion_tests.cpp assets/resources.qrc)
target_link_libraries(omamotion_tests PRIVATE omamotion_core Qt6::Test)
add_test(NAME omamotion_tests COMMAND omamotion_tests)
set_tests_properties(omamotion_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME="
)
