cmake_minimum_required(VERSION 3.15)

project(WavProcesser
    LANGUAGES CXX
    VERSION 0.1.0
    DESCRIPTION "Minimal WAV reader/writer"
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 默认使用 Release 构建
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 头文件核心库（header-only）
# 工程根目录与 include 目录都要加入搜索路径：main.cpp 以 "include/..." 引用，
# 而头文件之间以 "Fourcc.hpp" 这类同目录相对路径互相引用。
add_library(wavcore INTERFACE)
target_include_directories(wavcore INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_options(wavcore INTERFACE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Werror>
)

find_package(Threads REQUIRED)

add_executable(WavProcesser src/main.cpp)
target_link_libraries(WavProcesser PRIVATE wavcore Threads::Threads)

# 测试
enable_testing()

add_executable(codec_test tests/codec_test.cpp)
target_link_libraries(codec_test PRIVATE wavcore)
add_test(NAME codec COMMAND codec_test)

add_executable(envelope_test tests/envelope_test.cpp)
target_link_libraries(envelope_test PRIVATE wavcore)
add_test(NAME envelope COMMAND envelope_test)

add_executable(frequency_test tests/frequency_test.cpp)
target_link_libraries(frequency_test PRIVATE wavcore)
add_test(NAME frequency COMMAND frequency_test)

add_executable(render_test tests/render_test.cpp)
target_link_libraries(render_test PRIVATE wavcore)
add_test(NAME render COMMAND render_test)

add_executable(roundtrip_test tests/roundtrip_test.cpp)
target_link_libraries(roundtrip_test PRIVATE wavcore)
add_test(NAME roundtrip COMMAND roundtrip_test)
