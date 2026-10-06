cmake_minimum_required(VERSION 3.15)

project(WavProcesser
    LANGUAGES CXX
    VERSION 0.1.0
    DESCRIPTION "Minimal WAV reader/writer"
)

# 默认使用 Release 构建
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(WavProcesser main.cpp)

# C++20，禁用编译器扩展
set_target_properties(WavProcesser PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

# 工程根目录与 include 目录都要加入搜索路径。
target_include_directories(WavProcesser PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# 与 Makefile 保持一致的警告级别
target_compile_options(WavProcesser PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Werror>
)

