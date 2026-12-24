#pragma once

#include "wav/audio/AudioData.hpp"

#include <array>
#include <cstdint>

namespace wav::format
{

// WAV 采样格式判定，独立于 WavParser，便于复用与测试。
inline bool isSupportedCompression(uint16_t compressionCode) {
    return compressionCode == 1        // WAVE_FORMAT_PCM
        || compressionCode == 3        // WAVE_FORMAT_IEEE_FLOAT
        || compressionCode == 0xFFFE;  // WAVE_FORMAT_EXTENSIBLE
}

// 是否为浮点编码。Extensible 通过 GUID 前 4 字节（小端格式码）判定。
inline bool isFloatFormat(uint16_t compressionCode,
                          const std::array<uint8_t, 16>& subFormatGUID = {}) {
    switch (compressionCode) {
        case 1:    return false;
        case 3:    return true;
        case 0xFFFE:
            return subFormatGUID[0] == 0x03 && subFormatGUID[1] == 0x00
                && subFormatGUID[2] == 0x00 && subFormatGUID[3] == 0x00;
        default:   return false;
    }
}

// 由 fmt 字段推断采样类型；不支持返回 SampleType::Unknown。
// 32bit 关键区分：浮点 -> F32，整型 -> S32。
inline SampleType sampleTypeOf(uint16_t compressionCode,
                               uint16_t bitsPerSample,
                               const std::array<uint8_t, 16>& subFormatGUID = {}) {
    if (!isSupportedCompression(compressionCode)) return SampleType::Unknown;
    const bool isFloat = isFloatFormat(compressionCode, subFormatGUID);
    switch (bitsPerSample) {
        case 8:  return SampleType::U8;
        case 16: return SampleType::S16;
        case 24: return SampleType::S24;
        case 32: return isFloat ? SampleType::F32 : SampleType::S32;
        case 64: return SampleType::F64;
        default: return SampleType::Unknown;
    }
}

} // namespace wav::format
