cmake_minimum_required(VERSION 3.20)

project(all_trees_ui)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Путь к ImGui
set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/external/imgui)

# Исходники проекта
set(PROJECT_SOURCES
        main.cpp
        interface.cpp
        tree_visualizer.cpp

        avl.cpp
        red_black.cpp
        splay.cpp
        treap.cpp
        b.cpp
)

# Исходники ImGui
set(IMGUI_SOURCES
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp

        ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
        ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

add_executable(all_trees_ui
        ${PROJECT_SOURCES}
        ${IMGUI_SOURCES}
)

# Папки, в которых компилятор ищет заголовочные файлы
target_include_directories(all_trees_ui PRIVATE
        ${CMAKE_SOURCE_DIR}
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
)

# Библиотеки
find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)

target_link_libraries(all_trees_ui PRIVATE
        glfw
        OpenGL::GL
)