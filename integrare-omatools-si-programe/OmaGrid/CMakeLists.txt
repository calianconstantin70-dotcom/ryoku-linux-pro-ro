cmake_minimum_required(VERSION 3.22)
project(OmaGrid VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Gui Core Svg PrintSupport Concurrent Test Xml)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBZIP REQUIRED IMPORTED_TARGET libzip)
pkg_check_modules(PUGIXML REQUIRED IMPORTED_TARGET pugixml)

# Static core library shared between app binary and Qt6::Test suite
file(GLOB omagrid_sources CONFIGURE_DEPENDS src/*.cpp src/*.hpp)
list(REMOVE_ITEM omagrid_sources ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(omagrid_core STATIC ${omagrid_sources})
target_include_directories(omagrid_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(omagrid_core PUBLIC -Wall -Wextra -O2)
target_link_libraries(omagrid_core PUBLIC
    Qt6::Widgets
    Qt6::Gui
    Qt6::Core
    Qt6::Svg
    Qt6::PrintSupport
    Qt6::Concurrent
    Qt6::Xml
    PkgConfig::LIBZIP
    PkgConfig::PUGIXML
)

add_executable(omagrid src/main.cpp)
target_link_libraries(omagrid PRIVATE omagrid_core)
target_compile_definitions(omagrid PRIVATE OMAGRID_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
target_compile_definitions(omagrid_core PUBLIC OMAGRID_VERSION_STR="${PROJECT_VERSION}")

enable_testing()
add_executable(omagrid_tests tests/omagrid_tests.cpp)
target_link_libraries(omagrid_tests PRIVATE omagrid_core Qt6::Test)
add_test(NAME omagrid_tests COMMAND omagrid_tests)
set_tests_properties(omagrid_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=")
