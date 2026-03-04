cmake_minimum_required(VERSION 3.20)
project(mahjong VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# 使用 pybind11 的现代 FindPython 模式，避免旧版 FindPythonLibs 警告
set(PYBIND11_FINDPYTHON ON CACHE BOOL "Use modern FindPython in pybind11" FORCE)

option(BUILD_TESTS "Build C++ unit tests" ON)
option(BUILD_PYTHON "Build Python bindings" ON)

add_subdirectory(src)

if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/cpp)
endif()
