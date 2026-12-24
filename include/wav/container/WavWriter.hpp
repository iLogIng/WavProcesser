#pragma once

#include "wav/core/Fourcc.hpp"
#include "wav/core/WavLayout.hpp"
#include "wav/container/WavModel.hpp"
#include "wav/audio/AudioData.hpp"
#include "wav/io/ByteIO.hpp"
#include "wav/audio/SampleFormat.hpp"
#include "wav/codec/AdpcmBlock.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace wav
{

// NOTE: 当前写出路径直接写入 packed 头结构体，仍依赖小端宿主；
// WAV 头字段的字节序迁移到 core/Endian.hpp 暂时延后。

class WavWriter {
public:
    explicit WavWriter(ByteWriter& writer) : stream(writer) {}

    // 主要入口：格式完全由 AudioDataBuffer 决定，避免头部与载荷出现两份格式。
    void write(const AudioDataBuffer& audio) {
        WavFile file = makeWavFile(audio);
        writeEncoded(file, audio.data(), audio.byteSize());
    }

    // 兼容入口：显式给出 WavFile 时验证它与 AudioDataBuffer 完全一致。
    void write(const WavFile& file, const AudioDataBuffer& audio) {
        validateMatches(file, audio);
        writeEncoded(file, audio.data(), audio.byteSize());
    }

    // 写出任意编码载荷（PCM 或已编码的 ADPCM 字节）。
    // 尺寸在写第一字节前就算好，不 seek、不回填；要求 order-preserving 的 sink。
    void writeEncoded(const WavFile& file, const void* data, size_t n) {
        const FmtInfoBlock& fmt = file.fmt();
        if (fmt.channels == 0 || fmt.sampleRate == 0 || fmt.blockAlign == 0) {
            throw std::invalid_argument("WavWriter: invalid WAV format");
        }
        if (file.RIFF().riff_id != ChunkID::kRiff || file.RIFF().wave_id != ChunkID::kWave) {
            throw std::invalid_argument("WavWriter: invalid RIFF/WAVE header");
        }
        if (n % fmt.blockAlign != 0) {
            throw std::invalid_argument("WavWriter: audio payload is not frame-aligned");
        }
        if (n > std::numeric_limits<uint32_t>::max()) {
            throw std::length_error("WavWriter: data chunk exceeds RIFF limit");
        }

        const uint64_t fmtSize = file.fmt_size();
        if (fmtSize < sizeof(FmtInfoBlock) || fmtSize > std::numeric_limits<uint32_t>::max()) {
            throw std::length_error("WavWriter: invalid fmt chunk size");
        }
        if (!file.extraFmt().empty()) {
            if (fmtSize != sizeof(FmtInfoBlock) + file.extraFmt().size()) {
                throw std::length_error("WavWriter: invalid fmt extension size");
            }
        } else if (fmtSize > sizeof(FmtInfoBlockEx)) {
            throw std::length_error("WavWriter: invalid extensible fmt size");
        }

        const bool needsFact = fmt.compressionCode != 1;
        uint64_t factSamples = 0;
        if (needsFact) {
            factSamples = file.sampleLength();
            if (factSamples == 0 && fmt.compressionCode != 0x0011) {
                factSamples = n / fmt.blockAlign;
            }
            if (factSamples > std::numeric_limits<uint32_t>::max()) {
                throw std::length_error("WavWriter: sample count exceeds fact chunk limit");
            }
        }

        const uint64_t pad = n & 0x01u;
        const uint64_t riffSize = 4
            + (sizeof(ChunkHeader) + fmtSize)
            + (needsFact ? sizeof(ChunkHeader) + sizeof(uint32_t) : 0)
            + (sizeof(ChunkHeader) + n + pad);
        if (riffSize > std::numeric_limits<uint32_t>::max()) {
            throw std::length_error("WavWriter: RIFF file exceeds 4 GiB limit");
        }

        // 一次性写出完整头与载荷：所有大小都已在上面确定，无需回填。
        RiffHeader riff = file.RIFF();
        riff.riff_size = static_cast<uint32_t>(riffSize);
        stream.write_exact(&riff, sizeof(riff));

        ChunkHeader fmtHeader{ChunkID::kFmt, static_cast<uint32_t>(fmtSize)};
        stream.write_exact(&fmtHeader, sizeof(fmtHeader));
        if (!file.extraFmt().empty()) {
            stream.write_exact(&file.fmt(), sizeof(FmtInfoBlock));
            stream.write_exact(file.extraFmt().data(), file.extraFmt().size());
        } else {
            stream.write_exact(&file.exfmt(), static_cast<size_t>(fmtSize));
        }

        if (needsFact) {
            ChunkHeader factHeader{ChunkID::kFact, sizeof(uint32_t)};
            const uint32_t samples = static_cast<uint32_t>(factSamples);
            stream.write_exact(&factHeader, sizeof(factHeader));
            stream.write_exact(&samples, sizeof(samples));
        }

        ChunkHeader dataHeader{ChunkID::kData, static_cast<uint32_t>(n)};
        stream.write_exact(&dataHeader, sizeof(dataHeader));
        if (n > 0) {
            stream.write_exact(data, n);
        }
        if (pad != 0) {
            const uint8_t zero = 0;
            stream.write_exact(&zero, 1);
        }

        stream.flush();
    }

    // 把 S16 交错 PCM 编码为 IMA ADPCM 并写出
    void writeAdpcm(const AudioDataBuffer& pcm) {
        validateAudio(pcm);
        if (pcm.sampleType() != SampleType::S16) {
            throw std::invalid_argument("WavWriter: ADPCM input must be S16 PCM");
        }

        const int16_t* samples = reinterpret_cast<const int16_t*>(pcm.data());
        const size_t frames = pcm.frames();
        const std::vector<uint8_t> payload = ima::encode(samples, frames, pcm.channels());

        FmtInfoBlock fmt = {};
        fmt.compressionCode = 0x0011;                 // WAVE_FORMAT_IMA_ADPCM
        fmt.channels        = pcm.channels();
        fmt.sampleRate      = pcm.sampleRate();
        fmt.blockAlign      = ima::blockAlignFor(pcm.channels());
        fmt.bitsPerSample   = 4;
        const uint64_t bytesPerSec =
            static_cast<uint64_t>(pcm.sampleRate()) * fmt.blockAlign / ima::kSamplesPerBlock;
        if (bytesPerSec > std::numeric_limits<uint32_t>::max()) {
            throw std::length_error("WavWriter: ADPCM byte rate overflows");
        }
        fmt.bytesPerSec = static_cast<uint32_t>(bytesPerSec);

        std::vector<uint8_t> extra;
        extra.push_back(0x02); extra.push_back(0x00);                          // cbSize = 2
        extra.push_back(static_cast<uint8_t>(ima::kSamplesPerBlock & 0xFF));   // wSamplesPerBlock
        extra.push_back(static_cast<uint8_t>((ima::kSamplesPerBlock >> 8) & 0xFF));

        WavFile file;
        file.fmt(fmt);
        file.extraFmt(std::move(extra));
        file.sampleLength(frames);

        writeEncoded(file, payload.data(), payload.size());
    }

    // 兼容旧调用：采样率/声道数必须与缓冲区一致。
    void writeAdpcm(const AudioDataBuffer& pcm, uint32_t sampleRate, uint16_t channels) {
        if (pcm.sampleRate() != sampleRate || pcm.channels() != channels) {
            throw std::invalid_argument("WavWriter: ADPCM metadata mismatch");
        }
        writeAdpcm(pcm);
    }

private:
    static void validateAudio(const AudioDataBuffer& audio) {
        if (audio.channels() == 0 || audio.sampleRate() == 0) {
            throw std::invalid_argument("WavWriter: invalid audio buffer metadata");
        }
        switch (audio.sampleType()) {
            case SampleType::U8:
            case SampleType::S16:
            case SampleType::S24:
            case SampleType::S32:
            case SampleType::F32:
            case SampleType::F64:
                break;
            default:
                throw std::invalid_argument("WavWriter: unknown sample type");
        }
        if (audio.frameSize() == 0
            || audio.frameSize() > std::numeric_limits<uint16_t>::max()) {
            throw std::invalid_argument("WavWriter: invalid frame size");
        }
        if (audio.byteSize() % audio.frameSize() != 0) {
            throw std::invalid_argument("WavWriter: audio buffer has a partial frame");
        }
    }

    static WavFile makeWavFile(const AudioDataBuffer& audio) {
        validateAudio(audio);

        const bool isFloat = audio.sampleType() == SampleType::F32
                          || audio.sampleType() == SampleType::F64;
        FmtInfoBlock fmt = {};
        fmt.compressionCode = isFloat ? 3 : 1;   // IEEE float / PCM
        fmt.channels        = audio.channels();
        fmt.sampleRate      = audio.sampleRate();
        fmt.blockAlign      = static_cast<uint16_t>(audio.frameSize());
        fmt.bitsPerSample   = static_cast<uint16_t>(audio.bytesPerSample() * 8);

        const uint64_t bytesPerSec =
            static_cast<uint64_t>(fmt.blockAlign) * fmt.sampleRate;
        if (bytesPerSec > std::numeric_limits<uint32_t>::max()) {
            throw std::length_error("WavWriter: byte rate overflows");
        }
        fmt.bytesPerSec = static_cast<uint32_t>(bytesPerSec);

        WavFile file;
        file.fmt(fmt);
        if (fmt.compressionCode != 1) {
            file.sampleLength(audio.frames());
        }
        return file;
    }

    static void validateMatches(const WavFile& file, const AudioDataBuffer& audio) {
        validateAudio(audio);
        const FmtInfoBlock& fmt = file.fmt();
        if (file.RIFF().riff_id != ChunkID::kRiff || file.RIFF().wave_id != ChunkID::kWave) {
            throw std::invalid_argument("WavWriter: invalid RIFF/WAVE header");
        }
        if (fmt.channels != audio.channels() || fmt.sampleRate != audio.sampleRate()) {
            throw std::invalid_argument("WavWriter: channels/sampleRate mismatch");
        }
        if (fmt.blockAlign != audio.frameSize()) {
            throw std::invalid_argument("WavWriter: blockAlign mismatch");
        }
        const uint64_t expectedBytesPerSec =
            static_cast<uint64_t>(fmt.blockAlign) * fmt.sampleRate;
        if (fmt.bytesPerSec != expectedBytesPerSec) {
            throw std::invalid_argument("WavWriter: bytesPerSec mismatch");
        }
        const SampleType headerType = format::sampleTypeOf(
            fmt.compressionCode, fmt.bitsPerSample, file.exfmt().subFormatGUID);
        if (headerType != audio.sampleType()) {
            throw std::invalid_argument("WavWriter: sample format mismatch");
        }
        if (fmt.compressionCode != 1 && file.sampleLength() != 0
            && file.sampleLength() != audio.frames()) {
            throw std::invalid_argument("WavWriter: sample count mismatch");
        }
    }

    ByteWriter& stream;
};
    
} // namespace wav
