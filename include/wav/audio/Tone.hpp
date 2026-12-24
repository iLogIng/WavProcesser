#pragma once

#include "wav/audio/AudioData.hpp"
#include "wav/audio/SampleCodec.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace wav::signal
{

// 单频正弦测试音：frequencyHz 为频率，amplitude 为归一化峰值，
// phaseRadians 为初相。所有声道使用同一个信号。
struct Tone
{
    double frequencyHz = 440.0;
    double amplitude = 0.5;
    double phaseRadians = 0.0;
};

namespace detail
{

inline void validateTone(const Tone& tone, const AudioFormat& format)
{
    if (format.sampleRate == 0) {
        throw std::invalid_argument("Tone: sampleRate must be greater than 0");
    }
    if (format.channels == 0) {
        throw std::invalid_argument("Tone: channels must be greater than 0");
    }
    if (format.sampleType == SampleType::Unknown
        || sample_codec::sampleBytes(format.sampleType) == 0) {
        throw std::invalid_argument("Tone: unknown sample type");
    }
    if (!std::isfinite(tone.frequencyHz) || tone.frequencyHz < 0.0) {
        throw std::invalid_argument("Tone: frequency must be finite and non-negative");
    }
    if (2.0 * tone.frequencyHz >= static_cast<double>(format.sampleRate)) {
        throw std::invalid_argument("Tone: frequency must be below Nyquist");
    }
    if (!std::isfinite(tone.amplitude)
        || tone.amplitude < 0.0 || tone.amplitude > 1.0) {
        throw std::invalid_argument("Tone: amplitude must be within [0, 1]");
    }
    if (!std::isfinite(tone.phaseRadians)) {
        throw std::invalid_argument("Tone: phase must be finite");
    }
}

inline double sampleAt(const Tone& tone, double angularFrequency,
                       std::uint64_t frame) noexcept
{
    return tone.amplitude
         * std::sin(angularFrequency * static_cast<double>(frame)
                    + tone.phaseRadians);
}

inline std::size_t frameCountFor(const AudioFormat& format, double durationSeconds)
{
    if (!std::isfinite(durationSeconds) || durationSeconds <= 0.0) {
        throw std::invalid_argument("Tone: duration must be positive and finite");
    }

    const double exactFrames =
        durationSeconds * static_cast<double>(format.sampleRate);
    if (!std::isfinite(exactFrames)) {
        throw std::invalid_argument("Tone: duration is out of range");
    }
    if (exactFrames >= static_cast<double>(std::numeric_limits<long long>::max())) {
        throw std::length_error("Tone: sequence is too long");
    }

    const long long rounded = std::llround(exactFrames);
    if (rounded <= 0) {
        throw std::invalid_argument("Tone: duration produces no frames");
    }
    if (static_cast<std::uintmax_t>(rounded)
        > static_cast<std::uintmax_t>(std::numeric_limits<std::size_t>::max())) {
        throw std::length_error("Tone: sequence is too long");
    }
    return static_cast<std::size_t>(rounded);
}

} // namespace detail

// 返回指定帧的归一化采样值，范围约为 [-amplitude, amplitude]。
// 该接口只计算信号值，不做 PCM 量化。
inline double toneSample(const Tone& tone,
                         const AudioFormat& format,
                         std::uint64_t frame)
{
    detail::validateTone(tone, format);
    const double angularFrequency =
        2.0 * std::numbers::pi_v<double>
        * tone.frequencyHz / static_cast<double>(format.sampleRate);
    return detail::sampleAt(tone, angularFrequency, frame);
}

// 按 AudioFormat 生成 durationSeconds 时长的单频正弦 PCM 序列。
inline AudioDataBuffer makeToneSequence(const Tone& tone,
                                        const AudioFormat& format,
                                        double durationSeconds)
{
    detail::validateTone(tone, format);
    const std::size_t frames = detail::frameCountFor(format, durationSeconds);

    AudioDataBuffer audio(format);
    const std::size_t frameSize = audio.frameSize();
    if (frameSize == 0
        || frames > std::numeric_limits<std::size_t>::max() / frameSize) {
        throw std::length_error("Tone: sequence size overflow");
    }
    audio.reserve(frames * frameSize);

    const double angularFrequency =
        2.0 * std::numbers::pi_v<double>
        * tone.frequencyHz / static_cast<double>(format.sampleRate);
    std::uint8_t encoded[8];
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const double sample = detail::sampleAt(
            tone, angularFrequency, static_cast<std::uint64_t>(frame));
        sample_codec::encode(format.sampleType, sample, encoded);
        for (std::uint16_t channel = 0; channel < format.channels; ++channel) {
            audio.append(encoded, audio.bytesPerSample());
        }
    }
    return audio;
}

} // namespace wav::signal
