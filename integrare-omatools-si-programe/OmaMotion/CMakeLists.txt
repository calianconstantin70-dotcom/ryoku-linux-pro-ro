cmake_minimum_required(VERSION 3.22)
project(OmaMotion VERSION 2.0.0 LANGUAGES CXX)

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

set(OMAMOTION_CORE_SOURCES
    i18n/i18n.hpp
    i18n/i18n.cpp

    src/core/model.hpp
    src/core/model.cpp
    src/core/project_io.hpp
    src/core/project_io.cpp
    src/core/undo_commands.hpp
    src/core/undo_commands.cpp

    src/gpu/effects_pipeline.hpp
    src/gpu/effects_pipeline.cpp
    src/gpu/compositor.hpp
    src/gpu/compositor.cpp
    src/gpu/video_exporter.hpp
    src/gpu/video_exporter.cpp

    src/tools/audio_sync.hpp
    src/tools/audio_sync.cpp
    src/tools/bg_remover.hpp
    src/tools/bg_remover.cpp
    src/tools/fantasi_ai.hpp
    src/tools/fantasi_ai.cpp

    src/widgets/studio_slider.hpp
    src/widgets/studio_slider.cpp
    src/widgets/layer_list_widget.hpp
    src/widgets/layer_list_widget.cpp
    src/widgets/curve_editor.hpp
    src/widgets/curve_editor.cpp
    src/widgets/preview_widget.hpp
    src/widgets/preview_widget.cpp
    src/widgets/timeline_widget.hpp
    src/widgets/timeline_widget.cpp

    src/ui/theme.hpp
    src/ui/theme.cpp
    src/ui/comp_settings_dialog.hpp
    src/ui/comp_settings_dialog.cpp
    src/ui/export_dialog.hpp
    src/ui/export_dialog.cpp
    src/ui/mainwindow.hpp
    src/ui/mainwindow.cpp
)

add_library(omamotion_core STATIC ${OMAMOTION_CORE_SOURCES})
target_include_directories(omamotion_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/i18n
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gpu
    ${CMAKE_CURRENT_SOURCE_DIR}/src/tools
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widgets
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
)
target_compile_options(omamotion_core PUBLIC -Wall -Wextra -O2)
target_link_libraries(omamotion_core PUBLIC
    Qt6::Widgets
    Qt6::Gui
    Qt6::Svg
    Qt6::Network
    Qt6::Concurrent
)

add_executable(omamotion src/main.cpp resources/resources.qrc)
target_link_libraries(omamotion PRIVATE omamotion_core)

enable_testing()
add_executable(omamotion_tests tests/omamotion_tests.cpp resources/resources.qrc)
target_link_libraries(omamotion_tests PRIVATE omamotion_core Qt6::Test)
add_test(NAME omamotion_tests COMMAND omamotion_tests)
set_tests_properties(omamotion_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME="
)
