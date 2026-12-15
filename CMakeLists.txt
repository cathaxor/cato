cmake_minimum_required(VERSION 3.20)
project(Cato VERSION 1.3.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Configure output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_BINARY_DIR}/bin)

# Windows Subsystem and UTF-8 execution
if(MSVC)
    add_compile_options(/utf-8 /W4 /permissive-)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
endif()

include_directories(include)

set(SOURCES
    src/main.cpp
    src/log.cpp
    src/config.cpp
    src/gl_renderer.cpp
    src/cat_graphics.cpp
    src/companion.cpp
    src/window_surface.cpp
    src/window_tracker.cpp
    src/eye_break.cpp
    src/tray.cpp
    src/about.cpp
    src/settings_window.cpp
    src/emotion.cpp
    src/cursor_interaction.cpp
    src/toy.cpp
    src/skin_manager.cpp
    src/day_night.cpp
    src/update_manager.cpp
    src/sound_system.cpp
)

set(HEADERS
    include/resource.h
    include/log.h
    include/config.h
    include/gl_renderer.h
    include/cat_graphics.h
    include/companion.h
    include/window_surface.h
    include/window_tracker.h
    include/eye_break.h
    include/tray.h
    include/about.h
    include/settings_window.h
    include/emotion.h
    include/cursor_interaction.h
    include/toy.h
    include/skin_manager.h
    include/day_night.h
    include/update_manager.h
    include/sound_system.h
)

set(RESOURCES
    resources/cato.rc
)

add_executable(Cato WIN32 ${SOURCES} ${HEADERS} ${RESOURCES})

set_target_properties(Cato PROPERTIES
    OUTPUT_NAME "Cato"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)

target_link_libraries(Cato PRIVATE
    opengl32
    gdi32
    user32
    dwmapi
    shell32
    advapi32
    wininet
    windowscodecs
    ole32
    winmm
)
