#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

enum class SampleType : uint8_t
{
    U8, S16, S24, S32, F32, F64,
    Unknown,
};

// data chunk 音频数据
class AudioDataBuffer
{
public:
    AudioDataBuffer(const AudioDataBuffer&) = default;
    AudioDataBuffer& operator =(const AudioDataBuffer&) = default;
    AudioDataBuffer(AudioDataBuffer&&) = default;
    AudioDataBuffer& operator =(AudioDataBuffer&&) = default;

    AudioDataBuffer(SampleType st, uint16_t ch, uint32_t rate) {
        type = st;
        channels_ = ch;
        sampleRate_ = rate;
        switch (st) {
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

    void push_byte(uint8_t v) {
        bytes.push_back(v);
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

    SampleType sampleType() const { return type; }
    uint16_t   channels() const { return channels_; }
    uint32_t   sampleRate() const { return sampleRate_; }

    const unsigned char *data() const { return bytes.data(); }

    std::size_t bytesPerSample() const { return bitsPerSample / 8; }
    std::size_t frameSize() const { return channels_ * bytesPerSample(); }
    std::size_t frames() const {
        const std::size_t fsize = frameSize();
        return fsize ? bytes.size() / fsize : 0;
    }

    std::size_t byteSize() const { return bytes.size(); }

    double duration() const {
        if (sampleRate_ == 0 || frameSize() == 0) return 0.0;
        return static_cast<double>(frames()) / sampleRate_;
    }

    void clear() { bytes.clear(); }

private:
    SampleType  type;
    uint16_t    bitsPerSample;
    uint16_t    channels_;
    uint32_t    sampleRate_;
    std::vector<uint8_t> bytes;
};

// ------------------------------------------------------------------
// 采样块数据
// SampleT      数据类型    U8/S16/S24/S32/F32/F64
// Channels     通道数量    1/2/4/8
// template<typename SampleT, size_t Channels = 1>
// using SampleFrame = std::array<SampleT, Channels>;
// 
// template<typename SampleT, size_t Channels = 1>
// using SampleBlock = std::vector<SampleFrame<SampleT, Channels>>;
// 
// template<typename SampleT, size_t Channels = 1>
// class SampleView
// {
// 
// };
