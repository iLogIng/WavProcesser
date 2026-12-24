#pragma once

#include <cstddef>
#include <cstdint>

namespace wav::endian
{

// WAV 使用小端字节序。这里只处理字节与无符号位模式，
// 不负责符号扩展、取值范围检查或采样格式语义。

inline std::uint16_t load_le16(const std::uint8_t* src) noexcept {
    const std::uint16_t lo = src[0];
    const std::uint16_t hi = src[1];
    return static_cast<std::uint16_t>(lo | static_cast<std::uint16_t>(hi << 8));
}

inline std::uint32_t load_le24(const std::uint8_t* src) noexcept {
    return static_cast<std::uint32_t>(src[0])
         | (static_cast<std::uint32_t>(src[1]) << 8)
         | (static_cast<std::uint32_t>(src[2]) << 16);
}

inline std::uint32_t load_le32(const std::uint8_t* src) noexcept {
    return static_cast<std::uint32_t>(src[0])
         | (static_cast<std::uint32_t>(src[1]) << 8)
         | (static_cast<std::uint32_t>(src[2]) << 16)
         | (static_cast<std::uint32_t>(src[3]) << 24);
}

inline std::uint64_t load_le64(const std::uint8_t* src) noexcept {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < 8; ++i) {
        value |= static_cast<std::uint64_t>(src[i]) << (8 * i);
    }
    return value;
}

inline void store_le16(std::uint8_t* dst, std::uint16_t value) noexcept {
    dst[0] = static_cast<std::uint8_t>(value);
    dst[1] = static_cast<std::uint8_t>(value >> 8);
}

// 只写出低 24 位，高位由调用方负责限制或屏蔽。
inline void store_le24(std::uint8_t* dst, std::uint32_t value) noexcept {
    dst[0] = static_cast<std::uint8_t>(value);
    dst[1] = static_cast<std::uint8_t>(value >> 8);
    dst[2] = static_cast<std::uint8_t>(value >> 16);
}

inline void store_le32(std::uint8_t* dst, std::uint32_t value) noexcept {
    dst[0] = static_cast<std::uint8_t>(value);
    dst[1] = static_cast<std::uint8_t>(value >> 8);
    dst[2] = static_cast<std::uint8_t>(value >> 16);
    dst[3] = static_cast<std::uint8_t>(value >> 24);
}

inline void store_le64(std::uint8_t* dst, std::uint64_t value) noexcept {
    for (std::size_t i = 0; i < 8; ++i) {
        dst[i] = static_cast<std::uint8_t>(value >> (8 * i));
    }
}

} // namespace wav::endian
