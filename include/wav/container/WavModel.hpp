#pragma once

#include <utility>
#include <vector>

#include "wav/core/Fourcc.hpp"
#include "wav/core/WavLayout.hpp"

namespace wav
{

class WavFormat
{
private:
    FmtInfoBlockEx format;      // 基础的 16 字节，永远有效
    bool extensible = false;    // 是否启用扩展

public:

    WavFormat() = default;

    WavFormat(const WavFormat&) = delete;
    WavFormat& operator =(const WavFormat&) = delete;
    WavFormat(WavFormat&&) = default;
    WavFormat& operator =(WavFormat&&) = default;
    ~WavFormat() = default;


    WavFormat(const FmtInfoBlock& fmt) {
        format.baseFmt = fmt;
        format.baseFmt.blockAlign = fmt.channels * fmt.bitsPerSample / 8;
        format.baseFmt.bytesPerSec = format.baseFmt.blockAlign * fmt.sampleRate;
        extensible = false;
    }

    WavFormat(const FmtInfoBlockEx& exfmt)
        : WavFormat(exfmt.baseFmt)
    {
        format.cbsize = exfmt.cbsize;
        format.validBitsPerSample = exfmt.validBitsPerSample;
        format.channelMask = exfmt.channelMask;
        format.subFormatGUID = exfmt.subFormatGUID;
        extensible = true;
    }

    bool isExtensible() const { return extensible; }
    bool isPcm() const { return fmt().compressionCode == 1; }
    bool isValidFmt() const {
        uint16_t blockAlign = fmt().channels * fmt().bitsPerSample / 8;
        uint16_t bytesPerSec = fmt().blockAlign * fmt().sampleRate;
        return fmt().blockAlign == blockAlign
            && fmt().bytesPerSec == bytesPerSec;
    }

    void fmt(FmtInfoBlock v) { format.baseFmt = v; extensible = false; }
    void exfmt(FmtInfoBlockEx v) { format = v; extensible = true; }

    FmtInfoBlock&           fmt()           { return format.baseFmt; }
    const FmtInfoBlock&     fmt() const     { return format.baseFmt; }
    FmtInfoBlockEx&         exfmt()         { return format; }
    const FmtInfoBlockEx&   exfmt() const   { return format; }

}; // struct WavFormat

// 块实体的文件位置
struct ChunkEntity
{
    enum class Kind { Fmt, Data, Other, };
    FourCC      id      = {};
    Kind        kind = Kind::Other;
    size_t      offset  = 0;    // chunk 头
    size_t      payload = 0;    // 载荷大小
    
    size_t      begin() const { return offset; }
    size_t      data()  const { return offset + sizeof(ChunkHeader); }
    size_t      end()   const { return offset + sizeof(ChunkHeader) + payload; }
}; // struct ChunkEntity

// Wav 格式文件
class WavFile
{
public:
    WavFile() = default;

    WavFile(const RiffHeader& r, WavFormat&& wavFormat)
        : riff(r)
        , format(std::move(wavFormat))
    {}

    const FmtInfoBlock& fmt() const { return format.fmt(); }
    const FmtInfoBlockEx& exfmt() const { return format.exfmt(); }
    const WavFormat& wavFormat() const { return format; }
    const RiffHeader& RIFF() const { return riff; }
    RiffHeader&       RIFF()       { return riff; }
    const size_t& audioDataSize() const { return audioBytes; }
    uint32_t riff_size() const { return riff.riff_size; }
    // 通用 fmt 扩展字节（如 ADPCM 的 cbSize/wSamplesPerBlock）；非空时优先
    const std::vector<uint8_t>& extraFmt() const { return extraFmtBytes; }
    size_t sampleLength() const { return sampleLengthValue; }   // fact: 每声道样本数

    // 返回要写出的 fmt 块字节数
    size_t fmt_size() const {
        if (!extraFmtBytes.empty()) {
            return sizeof(FmtInfoBlock) + extraFmtBytes.size();
        }
        uint16_t exsize = 0;
        if (format.isExtensible()) {
            exsize += exfmt().cbsize == 0 ? 0 : 2;
            exsize += exfmt().validBitsPerSample == 0 ? 0 : 2;
            exsize += exfmt().channelMask == 0 ? 0 : 4;
            exsize += exfmt().subFormatGUID.empty() ? 0 : 16;
        }
        return sizeof(FmtInfoBlock) + exsize;
    }

    void exfmt(FmtInfoBlockEx v) { format.exfmt(v); }
    void fmt(FmtInfoBlock v) { format.fmt(v); }
    void extraFmt(std::vector<uint8_t> v) { extraFmtBytes = std::move(v); }
    void sampleLength(size_t v) { sampleLengthValue = v; }
    void riff_size(uint32_t v) { riff.riff_size = v; }
    void riff_id(FourCC v) { riff.riff_id = v; }
    void audioDataSize(size_t v) { audioBytes = v; }

    void push_chunk(ChunkEntity entity) { return chunks.push_back(entity); }
    const std::vector<ChunkEntity>& chunkEntities() const { return chunks; }

    double duration() const {
        const uint32_t bps = format.fmt().bytesPerSec;
        if (bps == 0)
            return 0.0;
        return static_cast<double>(audioBytes) / bps;
    }

private:
    RiffHeader                  riff;
    WavFormat                   format;
    std::vector<ChunkEntity>    chunks = {};
    size_t                      audioBytes = 0;
    std::vector<uint8_t>        extraFmtBytes = {};
    size_t                      sampleLengthValue = 0;
}; // struct WavFile

} // namespace wav
