#pragma once

#include "wav/core/Endian.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace wav
{

enum class SampleType : uint8_t
{
    U8, S16, S24, S32, F32, F64,
    Unknown,
};

// 音频采样格式；不包含 WAV 容器字段，也不持有采样数据。
struct AudioFormat
{
    SampleType sampleType = SampleType::S16;
    uint16_t channels = 1;
    uint32_t sampleRate = 44'100;
};

// data chunk 音频数据
class AudioDataBuffer
{
public:
    AudioDataBuffer(const AudioDataBuffer&) = default;
    AudioDataBuffer& operator =(const AudioDataBuffer&) = default;
    AudioDataBuffer(AudioDataBuffer&&) = default;
    AudioDataBuffer& operator =(AudioDataBuffer&&) = default;

    AudioDataBuffer(SampleType st, uint16_t ch, uint32_t rate)
        : AudioDataBuffer(AudioFormat{st, ch, rate}) {}

    explicit AudioDataBuffer(const AudioFormat& fmt)
        : format_(fmt)
    {
        switch (fmt.sampleType) {
            case SampleType::U8:
                bitsPerSample = 8; break;
            case SampleType::S16:
                bitsPerSample = 16; break;
            case SampleType::S24:
                bitsPerSample = 24; break;
            case SampleType::S32:
            case SampleType::F32:
                bitsPerSample = 32; break;
            case SampleType::F64:
                bitsPerSample = 64; break;
            default:
                bitsPerSample = 0;
                break;
        }
    }

    // 原始字节写：调用方自行保证内容已经是目标采样格式和字节序
    void push_byte(uint8_t v) {
        bytes.push_back(v);
    }

    // 类型相关写入：按当前 SampleType 校验，并按 WAV 的小端序编码。
    // 这些函数写入的是原始采样值，不是归一化值。
    void push_u8(std::uint8_t v) {
        requireType(SampleType::U8);
        bytes.push_back(v);
    }

    void push_s16(std::int16_t v) {
        requireType(SampleType::S16);
        std::uint8_t encoded[2];
        endian::store_le16(encoded, static_cast<std::uint16_t>(v));
        append(encoded, sizeof(encoded));
    }

    void push_s24(std::int32_t v) {
        requireType(SampleType::S24);
        constexpr std::int32_t minValue = -(std::int32_t{1} << 23);
        constexpr std::int32_t maxValue = (std::int32_t{1} << 23) - 1;
        if (v < minValue || v > maxValue) {
            throw std::out_of_range("AudioDataBuffer: S24 sample out of range");
        }
        std::uint8_t encoded[3];
        endian::store_le24(encoded, static_cast<std::uint32_t>(v));
        append(encoded, sizeof(encoded));
    }

    void push_s32(std::int32_t v) {
        requireType(SampleType::S32);
        std::uint8_t encoded[4];
        endian::store_le32(encoded, static_cast<std::uint32_t>(v));
        append(encoded, sizeof(encoded));
    }

    void push_f32(float v) {
        requireType(SampleType::F32);
        std::uint8_t encoded[4];
        endian::store_le32(encoded, std::bit_cast<std::uint32_t>(v));
        append(encoded, sizeof(encoded));
    }

    void push_f64(double v) {
        requireType(SampleType::F64);
        std::uint8_t encoded[8];
        endian::store_le64(encoded, std::bit_cast<std::uint64_t>(v));
        append(encoded, sizeof(encoded));
    }

    // 追加一帧（frameSize() 字节），逐通道内容已由调用方编码
    void append_frame(const uint8_t* frameBytes) {
        bytes.insert(bytes.end(), frameBytes, frameBytes + frameSize());
    }

    void append(const uint8_t* data, std::size_t n) {
        bytes.insert(bytes.end(), data, data + n);
    }

    void reserve(std::size_t n) {
        bytes.reserve(n);
    }

    const AudioFormat& format() const { return format_; }
    SampleType sampleType() const { return format_.sampleType; }
    uint16_t   channels() const { return format_.channels; }
    uint32_t   sampleRate() const { return format_.sampleRate; }

    const unsigned char *data() const { return bytes.data(); }

    std::size_t bytesPerSample() const { return bitsPerSample / 8; }
    std::size_t frameSize() const { return format_.channels * bytesPerSample(); }
    std::size_t frames() const {
        const std::size_t fsize = frameSize();
        return fsize ? bytes.size() / fsize : 0;
    }

    std::size_t byteSize() const { return bytes.size(); }

    double duration() const {
        if (format_.sampleRate == 0 || frameSize() == 0) return 0.0;
        return static_cast<double>(frames()) / format_.sampleRate;
    }

    void clear() { bytes.clear(); }

private:
    void requireType(SampleType expected) const {
        if (format_.sampleType != expected) {
            throw std::invalid_argument("AudioDataBuffer: sample type mismatch");
        }
    }

    AudioFormat format_;
    uint16_t bitsPerSample;
    std::vector<uint8_t> bytes;
};

} // namespace wav
