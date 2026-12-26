cmake_minimum_required(VERSION 3.22)
project(OmaWord VERSION 1.0.0 LANGUAGES CXX)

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

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Svg
    PrintSupport
    Concurrent
    Xml
    Test
)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBZIP REQUIRED IMPORTED_TARGET libzip)
pkg_check_modules(PUGIXML REQUIRED IMPORTED_TARGET pugixml)
pkg_check_modules(HUNSPELL REQUIRED IMPORTED_TARGET hunspell)

file(GLOB omaword_sources CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp
)
list(REMOVE_ITEM omaword_sources ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(omaword_core STATIC ${omaword_sources})
target_include_directories(omaword_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(omaword_core PUBLIC -Wall -Wextra -O2)
target_link_libraries(omaword_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Svg
    Qt6::PrintSupport
    Qt6::Concurrent
    Qt6::Xml
    PkgConfig::LIBZIP
    PkgConfig::PUGIXML
    PkgConfig::HUNSPELL
)

add_executable(omaword src/main.cpp)
target_link_libraries(omaword PRIVATE omaword_core)

enable_testing()
add_executable(omaword_tests tests/omaword_tests.cpp)
target_link_libraries(omaword_tests PRIVATE omaword_core Qt6::Test)
add_test(NAME omaword_tests COMMAND omaword_tests)
set_tests_properties(omaword_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME="
)
