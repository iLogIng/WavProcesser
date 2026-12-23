#pragma once

#include "wav/Fourcc.hpp"
#include "wav/WavLayout.hpp"
#include "wav/WavModel.hpp"
#include "wav/AudioData.hpp"
#include "wav/ByteIO.hpp"
#include "wav/AdpcmBlock.hpp"

#include <cstdint>
#include <vector>

namespace wav
{

class WavWriter {
public:
    explicit WavWriter(ByteWriter& writer) : stream(writer) {}

    void write(const WavFile& file, const AudioDataBuffer& buffer) {
        writeEncoded(file, buffer.data(), buffer.byteSize());
    }

    // 写出任意编码负载（PCM 或已编码的 ADPCM 字节）
    void writeEncoded(const WavFile& file, const void* data, size_t n) {
        const uint32_t fmt_size = file.fmt_size();

        // 1. RIFF 头（riff_size 占位）
        const uint64_t riffSizePos = stream.tellp() + 4;
        stream.write(&file.RIFF(), sizeof(RiffHeader));

        // 2. fmt chunk（base 16B + 通用扩展字节 或 Extensible 结构）
        ChunkHeader fmtHdr{ChunkID::kFmt, fmt_size};
        stream.write(&fmtHdr, sizeof(fmtHdr));
        if (!file.extraFmt().empty()) {
            stream.write(&file.fmt(), sizeof(FmtInfoBlock));
            stream.write(file.extraFmt().data(), file.extraFmt().size());
        } else {
            stream.write(&file.exfmt(), fmt_size);
        }

        // 3. fact chunk（非 PCM 需要：每声道样本数）
        if (file.fmt().compressionCode != 1 && file.sampleLength() > 0) {
            ChunkHeader factHdr{ChunkID::kFact, 4};
            stream.write(&factHdr, sizeof(factHdr));
            const uint32_t samples = static_cast<uint32_t>(file.sampleLength());
            stream.write(&samples, 4);
        }

        // 4. data chunk
        ChunkHeader dataHdr{ChunkID::kData, static_cast<uint32_t>(n)};
        stream.write(&dataHdr, sizeof(dataHdr));
        stream.write(data, n);

        // 5. 回填 riff_size
        const uint64_t end = stream.tellp();
        const uint32_t riff_size = static_cast<uint32_t>(end - 8);
        stream.seekp(static_cast<std::streamoff>(riffSizePos), std::ios::beg);
        stream.write(&riff_size, sizeof(riff_size));
        stream.seekp(static_cast<std::streamoff>(end), std::ios::beg);
    }

    // 把 S16 交错 PCM 编码为 IMA ADPCM 并写出
    void writeAdpcm(const AudioDataBuffer& pcm, uint32_t sampleRate, uint16_t channels) {
        const int16_t* samples = reinterpret_cast<const int16_t*>(pcm.data());
        const size_t frames = pcm.frames();
        const std::vector<uint8_t> payload = ima::encode(samples, frames, channels);

        FmtInfoBlock fmt = {};
        fmt.compressionCode = 0x0011;                 // WAVE_FORMAT_IMA_ADPCM
        fmt.channels        = channels;
        fmt.sampleRate      = sampleRate;
        fmt.blockAlign      = ima::blockAlignFor(channels);
        fmt.bitsPerSample   = 4;
        fmt.bytesPerSec     = static_cast<uint32_t>(
            static_cast<uint64_t>(sampleRate) * fmt.blockAlign / ima::kSamplesPerBlock);

        std::vector<uint8_t> extra;
        extra.push_back(0x02); extra.push_back(0x00);                          // cbSize = 2
        extra.push_back(static_cast<uint8_t>(ima::kSamplesPerBlock & 0xFF));   // wSamplesPerBlock
        extra.push_back(static_cast<uint8_t>((ima::kSamplesPerBlock >> 8) & 0xFF));

        RiffHeader riff = {ChunkID::kRiff, 0, ChunkID::kWave};
        WavFile file(riff, WavFormat{});   // 用默认 format，再直接填 base fmt（避免 PCM 重算）
        file.fmt(fmt);
        file.extraFmt(std::move(extra));
        file.sampleLength(frames);

        writeEncoded(file, payload.data(), payload.size());
    }

private:
    ByteWriter& stream;
};
    
} // namespace wav
