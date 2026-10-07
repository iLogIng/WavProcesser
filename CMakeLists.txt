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

# header-only 核心库；root 用于 melodies/…，include 用于 wav/…、synth/…
add_library(wavcore INTERFACE)
target_include_directories(wavcore INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_options(wavcore INTERFACE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Werror>
)

add_executable(WavProcesser src/main.cpp)
target_link_libraries(WavProcesser PRIVATE wavcore)

# 将全部作品渲染到指定目录（默认 ./output）
add_executable(render_all tools/render_all.cpp)
target_link_libraries(render_all PRIVATE wavcore)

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

add_executable(chord_test tests/chord_test.cpp)
target_link_libraries(chord_test PRIVATE wavcore)
add_test(NAME chord COMMAND chord_test)

add_executable(synth_voice_test tests/synth_voice_test.cpp)
target_link_libraries(synth_voice_test PRIVATE wavcore)
add_test(NAME synth_voice COMMAND synth_voice_test)

add_executable(timbre_test tests/timbre_test.cpp)
target_link_libraries(timbre_test PRIVATE wavcore)
add_test(NAME timbre COMMAND timbre_test)

add_executable(effect_test tests/effect_test.cpp)
target_link_libraries(effect_test PRIVATE wavcore)
add_test(NAME effect COMMAND effect_test)

add_executable(event_test tests/event_test.cpp)
target_link_libraries(event_test PRIVATE wavcore)
add_test(NAME event COMMAND event_test)

add_executable(adpcm_test tests/adpcm_test.cpp)
target_link_libraries(adpcm_test PRIVATE wavcore)
add_test(NAME adpcm COMMAND adpcm_test)

add_executable(file_io_test tests/file_io_test.cpp)
target_link_libraries(file_io_test PRIVATE wavcore)
add_test(NAME file_io COMMAND file_io_test)

add_executable(wav_parser_test tests/wav_parser_test.cpp)
target_link_libraries(wav_parser_test PRIVATE wavcore)
target_compile_definitions(wav_parser_test PRIVATE
    WAV_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
add_test(NAME wav_parser COMMAND wav_parser_test)
