cmake_minimum_required(VERSION 3.22.1)
project(libpatatas LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/imgui")

set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

add_library(patatas SHARED
    main.cpp
    ${IMGUI_SOURCES}
)

target_include_directories(patatas PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_compile_definitions(patatas PRIVATE
    IMGUI_IMPL_OPENGL_ES3
)

target_compile_options(patatas PRIVATE
    -O2
    -fvisibility=hidden
    -Wall
    -Wno-unused-function
)

target_link_libraries(patatas PRIVATE
    EGL
    GLESv3
    log
    dl
    m
)
