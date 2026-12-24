#pragma once

#include <array>
#include <cstdint>

#include "wav/core/Fourcc.hpp"

namespace wav
{

// NOTE: 这些 packed 结构体目前直接按宿主内存布局读写 WAV 头，
// 仍依赖小端宿主；头字段迁移到 core/Endian.hpp 暂时延后。

/**
 * WAV:
 *
 * 4B   "RIFF"      riff文件标记
 * 4B   文件大小    该文件的长度
 * 4B   "WAVE"      wav 文件类型
 *
 * 4B   "fmt "      格式化块标记
 * 4B   16          格式块信息的长度
 * 2B   格式类型    compressionCode     PCM = 1
 * 2B   通道数量    channels
 * 4B   采样率      sampleRate          44'100 / 48'000 Hz
 * 4B   传输率      bytesPerSec         sampleRate * blockAlign
 * 2B   块对齐      blockAlign          channels * bitesPerSample / 8
 * 2B   位深        bitsPerSample       每个采样点的数据大小 PCM U8/S16/S24/S32/F32/F64
 *
 * 36B
 *
 * \/ Extensible
 * 2B   实际使用的位数
 * 4B   通道遮罩
 * 16B  GUID
 * \/ ----------
 *
 * 4B   "data"      data块
 * 4B   数据段大小                      N * blockAlign
 *
 * 44B
 *
*/

// Riff 头
#pragma pack(push, 1)
struct RiffHeader {
    FourCC          riff_id = ChunkID::kRiff;   // "RIFF"
    uint32_t        riff_size = 0;              // 文件大小 - 8
    FourCC          wave_id = ChunkID::kWave;   // "WAVE"
}; // struct RiffHeader
#pragma pack(pop)
static_assert(sizeof(RiffHeader) == 12);

// 通用 Chunk 头
#pragma pack(push, 1)
struct ChunkHeader {
    FourCC          id;             // "fmt " / "data"
    uint32_t        data_size;      // 块信息大小
}; // struct ChunkHeader
#pragma pack(pop)
static_assert(sizeof(ChunkHeader) == 8);

// 格式化块信息
#pragma pack(push, 1)
struct FmtInfoBlock {
    uint16_t        compressionCode = 1;
    uint16_t        channels        = 0;
    uint32_t        sampleRate      = 0;
    uint32_t        bytesPerSec     = 0;
    uint16_t        blockAlign      = 0;
    uint16_t        bitsPerSample   = 0;
}; // struct FmtInfoBlock
#pragma pack(pop)
static_assert(sizeof(FmtInfoBlock) == 16);

// 扩展到格式化块信息
#pragma pack(push, 1)
struct FmtInfoBlockEx {
    FmtInfoBlock    baseFmt         = {};
    uint16_t        cbsize          = 0;
    uint16_t        validBitsPerSample = 0;
    uint32_t        channelMask        = 0;
    std::array<uint8_t, 16> subFormatGUID = {};
}; // struct FmtInfoBlockEx
#pragma pack(pop)
static_assert(sizeof(FmtInfoBlockEx) == 40);

} // namespace wav
