cmake_minimum_required(VERSION 4.0)
project(all_trees_ui)

set(CMAKE_CXX_STANDARD 20)

add_executable(all_trees_ui main.cpp
        avl.cpp
        avl.h
        treap.cpp
        treap.h
        splay.cpp
        splay.h
        red_black.cpp
        red_black.h
        b.cpp
        b.h)
