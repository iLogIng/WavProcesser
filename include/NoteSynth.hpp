#pragma once

#include "AudioData.hpp"
#include "Note.hpp"
#include "SampleCodec.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// 可配置的四段包络
struct AdsrConfig {
    double attack  = 0.005;
    double decay   = 0.0;
    double sustain = 1.0;
    double release = 0.05;
};

// 合成器配置
struct SynthConfig {
    uint32_t   sampleRate = 44100;
    double     amplitude  = 0.3;
    AdsrConfig envelope;
    bool       releaseProportional = false;   // release 随音符时长缩放
    double     releaseRatio        = 0.2;

    AdsrConfig envelopeFor(double duration) const {
        AdsrConfig e = envelope;
        if (releaseProportional && duration > 0.0) {
            e.release = std::min(e.release, duration * releaseRatio);
        }
        return e;
    }
};

namespace synth_detail {
inline constexpr double kPi = 3.14159265358979323846;
}

// 四段 ADSR 求值，t ∈ [0, duration]，返回 [0, 1]
inline double envelopeAt(double t, double duration, const AdsrConfig& cfg) {
    if (duration <= 0.0) return 0.0;

    const double attack  = std::max(0.0, cfg.attack);
    const double decay   = std::max(0.0, cfg.decay);
    const double sustain = std::clamp(cfg.sustain, 0.0, 1.0);
    const double release = std::max(0.0, cfg.release);

    // 各段需适配音符长度，避免互相重叠
    const double a = std::min(attack, duration);
    const double d = std::min(decay, duration - a);
    const double r = std::min(release, duration - a - d);

    if (t < a) {
        return a > 0.0 ? t / a : 1.0;
    }
    if (t < a + d) {
        const double k = d > 0.0 ? (t - a) / d : 1.0;
        return 1.0 - (1.0 - sustain) * k;
    }
    if (t < duration - r) {
        return sustain;
    }
    if (r > 0.0) {
        return sustain * (duration - t) / r;
    }
    return sustain;
}

// 单轨渲染：把音符序列渲染到 out 的所有通道（多声道时为 dual-mono）。
// 采用相位累加器，且按累计时间取整，长曲不产生累计漂移。
inline void renderMelody(const std::vector<ExNote>& notes,
                         AudioDataBuffer& out,
                         const SynthConfig& cfg) {
    const std::size_t chans      = out.channels();
    const std::size_t sampleSize = out.bytesPerSample();
    if (cfg.sampleRate == 0 || chans == 0 || sampleSize == 0) return;

    const double rate = static_cast<double>(cfg.sampleRate);

    double totalSeconds = 0.0;
    for (const auto& n : notes) totalSeconds += std::max(0.0, n.seconds);
    out.reserve(out.byteSize()
        + static_cast<std::size_t>(totalSeconds * rate) * out.frameSize());

    std::vector<uint8_t> frame(out.frameSize(), 0);
    double phase = 0.0;         // 周期数，保持在 [0, 1)
    double cumSeconds = 0.0;    // 累计起点时间

    for (const auto& n : notes) {
        const double dur = std::max(0.0, n.seconds);
        if (dur <= 0.0) continue;

        const uint64_t startFrame = static_cast<uint64_t>(std::llround(cumSeconds * rate));
        cumSeconds += dur;
        const uint64_t endFrame = static_cast<uint64_t>(std::llround(cumSeconds * rate));
        const uint64_t frames   = endFrame > startFrame ? endFrame - startFrame : 0;

        const double freq   = note_frequency_fast(n.note);
        const bool   silent = (n.note == Note::Rest) || !(freq > 0.0);
        const double step   = freq / rate;
        const AdsrConfig env = cfg.envelopeFor(dur);

        for (uint64_t i = 0; i < frames; ++i) {
            const double t = static_cast<double>(i) / rate;
            double v = 0.0;
            if (!silent) {
                v = std::sin(2.0 * synth_detail::kPi * phase)
                    * envelopeAt(t, dur, env) * cfg.amplitude * n.gain;
                phase += step;
                phase -= std::floor(phase);
            }
            for (std::size_t c = 0; c < chans; ++c) {
                sample_codec::encode(out.sampleType(), v, frame.data() + c * sampleSize);
            }
            out.append_frame(frame.data());
        }
    }
}
