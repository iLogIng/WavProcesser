cmake_minimum_required(VERSION 3.15)

project(WavProcesser
    LANGUAGES CXX
    VERSION 0.1.0
    DESCRIPTION "Minimal WAV reader/writer"
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# header-only WAV 核心库
add_library(wavcore INTERFACE)
target_include_directories(wavcore INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(PROJECT_IS_TOP_LEVEL)
# 默认使用 Release 构建
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    endif()

    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

    target_compile_options(wavcore INTERFACE
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Werror>
    )
    add_executable(WavProcesser src/main.cpp)
    target_link_libraries(WavProcesser PRIVATE wavcore)

# 测试
    enable_testing()

    add_executable(codec_test tests/codec_test.cpp)
    target_link_libraries(codec_test PRIVATE wavcore)
    add_test(NAME codec COMMAND codec_test)

    add_executable(endian_test tests/endian_test.cpp)
    target_link_libraries(endian_test PRIVATE wavcore)
    add_test(NAME endian COMMAND endian_test)

    add_executable(tone_test tests/tone_test.cpp)
    target_link_libraries(tone_test PRIVATE wavcore)
    add_test(NAME tone COMMAND tone_test)

    add_executable(roundtrip_test tests/roundtrip_test.cpp)
    target_link_libraries(roundtrip_test PRIVATE wavcore)
    add_test(NAME roundtrip COMMAND roundtrip_test)

    add_executable(adpcm_test tests/adpcm_test.cpp)
    target_link_libraries(adpcm_test PRIVATE wavcore)
    add_test(NAME adpcm COMMAND adpcm_test)

    add_executable(file_io_test tests/file_io_test.cpp)
    target_link_libraries(file_io_test PRIVATE wavcore)
    add_test(NAME file_io COMMAND file_io_test)

    add_executable(writer_test tests/writer_test.cpp)
    target_link_libraries(writer_test PRIVATE wavcore)
    add_test(NAME writer COMMAND writer_test)

    add_executable(wav_parser_test tests/wav_parser_test.cpp)
    target_link_libraries(wav_parser_test PRIVATE wavcore)
    target_compile_definitions(wav_parser_test PRIVATE
        WAV_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    add_test(NAME wav_parser COMMAND wav_parser_test)
endif()
