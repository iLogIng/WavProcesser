#pragma once

#include <string>
#include <array>

namespace wav
{

/**
 * RIFF
 * Chunk
 *  * fmt
 *  * LIST
 *  * fact
 *  * cue
 * data Chunk
 */

// RIFF 类型标识，固定 4 字节
using FourCC = std::array<char, 4>;

constexpr FourCC make_fourcc(const char (&s)[5]) {
    return {s[0], s[1], s[2], s[3]};
}

inline std::string to_string(FourCC id) {
    return std::string(id.data(), id.size());
}

namespace ChunkID {

inline constexpr FourCC kRiff = make_fourcc("RIFF");
inline constexpr FourCC kWave = make_fourcc("WAVE");
inline constexpr FourCC kFmt  = make_fourcc("fmt ");
inline constexpr FourCC kData = make_fourcc("data");
inline constexpr FourCC kJUNK = make_fourcc("JUNK");
inline constexpr FourCC kLIST = make_fourcc("LIST");
inline constexpr FourCC kFact = make_fourcc("fact");

} // namespace ChunkID

} // namespace wav
