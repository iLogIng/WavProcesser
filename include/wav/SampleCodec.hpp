#pragma once

#include "wav/AudioData.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace wav
{

// 采样格式编解码：在归一化浮点 [-1, 1] 与各 PCM/浮点格式的原始字节之间转换。
// 统一使用小端序，整数格式四舍五入并做满幅裁剪。
namespace sample_codec {

inline std::size_t sampleBytes(SampleType type) {
    switch (type) {
        case SampleType::U8:  return 1;
        case SampleType::S16: return 2;
        case SampleType::S24: return 3;
        case SampleType::S32: return 4;
        case SampleType::F32: return 4;
        case SampleType::F64: return 8;
        default:              return 0;
    }
}

namespace detail {

inline void writeLE(uint8_t* out, uint64_t value, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = static_cast<uint8_t>((value >> (8 * i)) & 0xFF);
    }
}

inline uint64_t readLE(const uint8_t* in, std::size_t n) {
    uint64_t value = 0;
    for (std::size_t i = 0; i < n; ++i) {
        value |= static_cast<uint64_t>(in[i]) << (8 * i);
    }
    return value;
}

} // namespace detail

// 将归一化值写入目标格式（out 至少 sampleBytes(type) 字节）
inline void encode(SampleType type, double normalized, uint8_t* out) {
    const double v = std::clamp(normalized, -1.0, 1.0);
    switch (type) {
        case SampleType::U8: {
            const double u = (v * 0.5 + 0.5) * 255.0;
            out[0] = static_cast<uint8_t>(std::lround(u));
            break;
        }
        case SampleType::S16: {
            const int32_t s = static_cast<int32_t>(std::lround(v * 32767.0));
            detail::writeLE(out, static_cast<uint16_t>(static_cast<int16_t>(s)), 2);
            break;
        }
        case SampleType::S24: {
            const int32_t s = static_cast<int32_t>(std::lround(v * 8388607.0));
            detail::writeLE(out, static_cast<uint32_t>(s), 3);
            break;
        }
        case SampleType::S32: {
            const int32_t s = static_cast<int32_t>(std::llround(v * 2147483647.0));
            detail::writeLE(out, static_cast<uint32_t>(s), 4);
            break;
        }
        case SampleType::F32: {
            const float f = static_cast<float>(v);
            std::memcpy(out, &f, sizeof(f));
            break;
        }
        case SampleType::F64: {
            std::memcpy(out, &v, sizeof(v));
            break;
        }
        default:
            break;
    }
}

// 将目标格式的原始字节解码为归一化值 [-1, 1]
inline double decode(SampleType type, const uint8_t* in) {
    switch (type) {
        case SampleType::U8: {
            const double u = static_cast<double>(in[0]) / 255.0;
            return u * 2.0 - 1.0;
        }
        case SampleType::S16: {
            const int16_t s = static_cast<int16_t>(detail::readLE(in, 2));
            return static_cast<double>(s) / 32767.0;
        }
        case SampleType::S24: {
            int32_t s = static_cast<int32_t>(detail::readLE(in, 3));
            if (s & 0x00800000) s |= ~0x00FFFFFF;      // 符号扩展
            return static_cast<double>(s) / 8388607.0;
        }
        case SampleType::S32: {
            const int32_t s = static_cast<int32_t>(detail::readLE(in, 4));
            return static_cast<double>(s) / 2147483647.0;
        }
        case SampleType::F32: {
            float f = 0.0f;
            std::memcpy(&f, in, sizeof(f));
            return static_cast<double>(f);
        }
        case SampleType::F64: {
            double d = 0.0;
            std::memcpy(&d, in, sizeof(d));
            return d;
        }
        default:
            return 0.0;
    }
}

} // namespace sample_codec

} // namespace wav
