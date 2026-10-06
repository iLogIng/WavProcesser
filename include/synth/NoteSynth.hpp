#pragma once

#include "wav/AudioData.hpp"
#include "synth/Chord.hpp"
#include "synth/Envelope.hpp"
#include "synth/Melody.hpp"
#include "synth/Note.hpp"
#include "synth/Timbre.hpp"
#include "wav/SampleCodec.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

// 削峰方式
enum class ClipMode { Hard, SoftClip, Lookahead };

// 合成器配置
struct SynthConfig {
    uint32_t   sampleRate = 44100;
    double     amplitude  = 0.3;
    AdsrConfig envelope;
    bool       releaseProportional = false;   // release 随音符时长缩放
    double     releaseRatio        = 0.2;
    ClipMode   clipMode            = ClipMode::SoftClip;   // 削峰方式（Hard/SoftClip/Lookahead）
    double     limiterCeiling      = 0.95;                 // Lookahead 天花板
    Timbre     timbre              = {};      // 默认音色（Track::timbre 可覆盖）
    double     humanize            = 0.0;     // 秒；每音符起点抖动上限（0=关）
    bool       autoGain            = false;   // 按并发声部数平滑压缩，给混音留 headroom
    double     autoGainTau         = 0.05;    // 自动增益平滑时间常数（秒）
    double     stereoSpread        = 0.0;     // 立体声纵深：对 S 分量加 Haas 延迟（0=关）
    double     stereoDelayMs       = 8.0;     // Haas 延迟（毫秒）
    double     toneHigh            = 8000.0;  // Hz；总线高频搁架拐点（0=关）
    double     toneHighGain        = 0.7;     // 搁架高频增益（1=不变，0.7≈高频降 ~3dB）
    double     toneLow             = 0.0;     // Hz；总线低频搁架拐点（0=关）
    double     toneLowGain         = 1.0;     // 搁架低频增益（1=不变，0.6≈低频降 ~4dB）
    bool       dcBlock             = true;    // 总线上 ~20Hz 高通，去直流/隆隆

    AdsrConfig envelopeFor(double duration) const {
        AdsrConfig e = envelope;
        if (releaseProportional && duration > 0.0) {
            e.release = std::min(e.release, duration * releaseRatio);
        }
        return e;
    }
};

// 取该音符的有效包络：逐轨覆盖优先，再按需缩放 release
inline AdsrConfig effectiveEnvelope(const SynthConfig& cfg,
                                    const std::optional<AdsrConfig>& overrideEnv,
                                    double duration) {
    AdsrConfig e = overrideEnv ? *overrideEnv : cfg.envelope;
    if (cfg.releaseProportional && duration > 0.0) {
        e.release = std::min(e.release, duration * cfg.releaseRatio);
    }
    return e;
}

namespace synth_detail {
inline constexpr double kPi = 3.14159265358979323846;

// 平滑限幅：小信号近似线性，大信号渐近于 ±1
inline double softClip(double x) {
    return std::tanh(x);
}

// 单条轨道展开后的时间片段
struct Segment {
    uint64_t   start    = 0;
    uint64_t   end      = 0;
    double     step     = 0.0;   // 每采样前进的周期数
    bool       silent   = true;
    double     noteGain = 1.0;
    int        band     = 0;     // 音区（八度），用于选择带限波表
    AdsrConfig env;
};

inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}

// 二阶（RBJ）双二次滤波器
struct Biquad {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;

    inline double process(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

inline Biquad designLowpass(double fc, double q, double rate) {
    fc = std::min(fc, rate * 0.45);
    const double w0 = 2.0 * kPi * fc / rate;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * std::max(0.05, q));
    const double a0 = 1.0 + alpha;
    Biquad bq;
    bq.b0 = (1.0 - cw) / 2.0 / a0;
    bq.b1 = (1.0 - cw) / a0;
    bq.b2 = bq.b0;
    bq.a1 = -2.0 * cw / a0;
    bq.a2 = (1.0 - alpha) / a0;
    return bq;
}

inline Biquad designHighpass(double fc, double q, double rate) {
    fc = std::min(fc, rate * 0.45);
    const double w0 = 2.0 * kPi * fc / rate;
    const double cw = std::cos(w0), sw = std::sin(w0);
    const double alpha = sw / (2.0 * std::max(0.05, q));
    const double a0 = 1.0 + alpha;
    Biquad bq;
    bq.b0 = (1.0 + cw) / 2.0 / a0;
    bq.b1 = -(1.0 + cw) / a0;
    bq.b2 = bq.b0;
    bq.a1 = -2.0 * cw / a0;
    bq.a2 = (1.0 - alpha) / a0;
    return bq;
}

inline std::vector<Segment> buildSegments(const std::vector<ExNote>& notes,
                                          double rate,
                                          const SynthConfig& cfg,
                                          const std::optional<AdsrConfig>& envOverride,
                                          double offsetSeconds,
                                          double humanizeSeconds,
                                          uint32_t seed,
                                          uint64_t& totalFrames) {
    std::vector<Segment> segs;
    double cum = 0.0;
    uint32_t noteIndex = 0;
    for (const auto& n : notes) {
        const double dur = std::max(0.0, n.seconds);
        if (dur <= 0.0) continue;

        // humanize：起点稍晚（音符略短，绝不与后一音重叠）
        double jitter = 0.0;
        if (humanizeSeconds > 0.0) {
            const double r = static_cast<double>(hash32(seed * 2654435761u + noteIndex * 40503u) & 0xFFFFu) / 65535.0;
            jitter = std::min(humanizeSeconds * r, dur * 0.9);
        }
        ++noteIndex;

        Segment seg;
        seg.start = static_cast<uint64_t>(std::llround((cum + offsetSeconds + jitter) * rate));
        cum += dur;
        seg.end = static_cast<uint64_t>(std::llround((cum + offsetSeconds) * rate));
        if (seg.end < seg.start) seg.end = seg.start;

        const double freq = note_frequency_fast(n.note);
        seg.silent   = (n.note == Note::Rest) || !(freq > 0.0);
        seg.step     = freq / rate;
        seg.noteGain = n.gain;
        seg.band     = seg.silent ? 0 : std::min(9, static_cast<int>(n.note) / 12);
        seg.env      = effectiveEnvelope(cfg, envOverride, dur);
        segs.push_back(seg);
    }
    totalFrames = static_cast<uint64_t>(std::llround((cum + offsetSeconds) * rate));
    return segs;
}

} // namespace synth_detail

// 四段 ADSR 求值，t ∈ [0, duration]，返回 [0, 1]
inline double envelopeAt(double t, double duration, const AdsrConfig& cfg) {
    if (duration <= 0.0) return 0.0;

    const double attack  = std::max(0.0, cfg.attack);
    const double decay   = std::max(0.0, cfg.decay);
    const double sustain = std::clamp(cfg.sustain, 0.0, 1.0);
    const double release = std::max(0.0, cfg.release);

    const double r = std::min(release, duration);
    const double remaining = duration - r;
    const double a = std::min(attack, remaining);
    const double d = std::min(decay, remaining - a);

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

inline void renderSong(const Song& song, AudioDataBuffer& out, const SynthConfig& cfg);

// 单轨渲染：把音符序列铺到 out 的所有通道。
inline void renderMelody(const std::vector<ExNote>& notes,
                         AudioDataBuffer& out,
                         const SynthConfig& cfg) {
    renderSong(songFromMelody(notes, out.channels()), out, cfg);
}

// 多轨渲染：每条 Track 独立推进相位与包络，逐帧混音后写入各通道。
// 支持逐通道独立音高，以及一条轨道扇出到多个通道并带独立增益。
inline void renderSong(const Song& song, AudioDataBuffer& out, const SynthConfig& cfg) {
    const std::size_t chans      = out.channels();
    const std::size_t sampleSize = out.bytesPerSample();
    if (cfg.sampleRate == 0 || chans == 0 || sampleSize == 0) return;

    const double rate = static_cast<double>(cfg.sampleRate);

    const auto onePoleCoeff = [rate](double fc) {
        const double f = std::min(fc, rate * 0.45);
        return f > 0.0 ? 1.0 - std::exp(-2.0 * synth_detail::kPi * f / rate) : 0.0;
    };

    struct Player {
        const Track*                        track = nullptr;
        std::vector<synth_detail::Segment>  segs;
        std::vector<std::vector<float>>     bands;   // 逐音区的带限波表
        std::size_t                         index = 0;
        double                              phase = 0.0;
        synth_detail::Biquad                hp, lp;      // 二阶高通/低通
        double                              hpCut = 0.0, lpCut = 0.0;
    };

    std::vector<Player> players;
    uint64_t maxFrames = 0;
    for (std::size_t ti = 0; ti < song.tracks.size(); ++ti) {
        const Track& t = song.tracks[ti];
        Player p;
        p.track = &t;
        uint64_t frames = 0;
        p.segs = synth_detail::buildSegments(t.notes, rate, cfg, t.envelope,
                                             t.offset, cfg.humanize,
                                             static_cast<uint32_t>(ti), frames);
        // 逐八度带限波表：谐波上限取 0.45·rate / 该八度最高音
        const Timbre tb = t.timbre ? *t.timbre : cfg.timbre;
        p.bands.resize(10);
        for (int b = 0; b < 10; ++b) {
            const double fHigh = 440.0 * std::pow(2.0, (12.0 * b + 11.0 - 69.0) / 12.0);
            const int cap = std::max(1, static_cast<int>(std::floor(0.45 * rate / fHigh)));
            p.bands[b] = synth_timbre::buildWavetableCapped(tb, cap);
        }
        if (t.lowpass > 0.0)  { p.lp = synth_detail::designLowpass(t.lowpass, t.lowpassQ, rate);   p.lpCut = t.lowpass; }
        if (t.highpass > 0.0) { p.hp = synth_detail::designHighpass(t.highpass, t.highpassQ, rate); p.hpCut = t.highpass; }
        maxFrames = std::max(maxFrames, frames);
        players.push_back(std::move(p));
    }

    out.reserve(out.byteSize() + static_cast<std::size_t>(maxFrames) * out.frameSize());

    std::vector<double>  mix(chans, 0.0);
    std::vector<uint8_t> frame(out.frameSize(), 0);

    const double agCoeff = cfg.autoGain
        ? 1.0 - std::exp(-1.0 / std::max(1e-6, cfg.autoGainTau) / rate)
        : 0.0;
    double agState = 1.0;

    // 立体声纵深：对 S 分量加 Haas 延迟
    std::vector<double> sDelay;
    std::size_t sIdx = 0;
    if (cfg.stereoSpread > 0.0 && chans >= 2) {
        const std::size_t n = static_cast<std::size_t>(std::max(1.0, std::round(cfg.stereoDelayMs * rate / 1000.0)));
        sDelay.assign(n, 0.0);
    }

    // 总线音色：DC 阻断（20Hz 高通）+ 高频搁架
    const double dcCoeff   = cfg.dcBlock ? onePoleCoeff(20.0) : 0.0;
    const double toneCoeff = cfg.toneHigh > 0.0 ? onePoleCoeff(cfg.toneHigh) : 0.0;
    const double lowCoeff  = cfg.toneLow > 0.0 ? onePoleCoeff(cfg.toneLow) : 0.0;
    std::vector<double> dcZ(chans, 0.0), toneZ(chans, 0.0), lowZ(chans, 0.0);

    // 前瞻限幅状态
    const std::size_t look = static_cast<std::size_t>(std::max(1.0, std::round(0.005 * rate)));
    const double limRel = std::exp(-1.0 / (0.100 * rate));
    const double limAtk = 1.0 - std::exp(-1.0 / (0.001 * rate));
    std::vector<std::vector<double>> dl;
    std::size_t dlIdx = 0;
    double limEnv = 0.0, limG = 1.0;
    if (cfg.clipMode == ClipMode::Lookahead) dl.assign(chans, std::vector<double>(look, 0.0));

    for (uint64_t f = 0; f < maxFrames; ++f) {
        std::fill(mix.begin(), mix.end(), 0.0);
        int active = 0;

        for (auto& p : players) {
            const auto& segs = p.segs;
            while (p.index < segs.size() && segs[p.index].end <= f) ++p.index;
            if (p.index >= segs.size()) continue;

            const auto& seg = segs[p.index];
            if (f < seg.start) continue;

            double v = 0.0;
            if (!seg.silent) {
                ++active;
                const double dur    = static_cast<double>(seg.end - seg.start) / rate;
                const double localT = static_cast<double>(f - seg.start) / rate;
                v = synth_timbre::wavetableRead(p.bands[seg.band], p.phase)
                    * envelopeAt(localT, dur, seg.env) * cfg.amplitude * seg.noteGain;
                p.phase += seg.step;
                p.phase -= std::floor(p.phase);
            }

            // 逐轨二阶滤波（先高通去浑浊，再低通定亮度）
            if (p.hpCut > 0.0) v = p.hp.process(v);
            if (p.lpCut > 0.0) v = p.lp.process(v);

            const auto& channels = p.track->channels;
            const auto& gains    = p.track->gains;
            if (channels.empty()) {
                if (chans == 1) {
                    mix[0] += v;
                } else {
                    const double ang = p.track->pan * (synth_detail::kPi * 0.5);
                    const double l0 = std::cos(ang), r0 = std::sin(ang);
                    const double mid = 0.5 * (l0 + r0), side = 0.5 * (l0 - r0);
                    const double l = mid + p.track->width * side;
                    const double r = mid - p.track->width * side;
                    mix[0] += v * l;
                    mix[1] += v * r;
                    for (std::size_t c = 2; c < chans; ++c) mix[c] += v * 0.5 * (l + r);
                }
            } else {
                for (std::size_t k = 0; k < channels.size(); ++k) {
                    const std::size_t c = channels[k];
                    if (c >= chans) continue;
                    const double g = (k < gains.size()) ? gains[k] : 1.0;
                    mix[c] += v * g;
                }
            }
        }

        if (cfg.autoGain) {
            const double target = 1.0 / std::sqrt(static_cast<double>(std::max(1, active)));
            agState += agCoeff * (target - agState);
            for (auto& m : mix) m *= agState;
        }

        if (!sDelay.empty()) {
            const double x = 0.5 * (mix[0] + mix[1]);
            const double delayed = sDelay[sIdx];
            sDelay[sIdx] = x;
            sIdx = (sIdx + 1) % sDelay.size();
            const double side = (x - delayed) * 0.5 * cfg.stereoSpread;
            mix[0] += side;
            mix[1] -= side;
        }

        // 总线 DC 阻断 + 高频搁架（柔化刺耳的高频）
        for (std::size_t c = 0; c < chans; ++c) {
            double x = mix[c];
            if (dcCoeff > 0.0) {
                dcZ[c] += dcCoeff * (x - dcZ[c]);
                x -= dcZ[c];
            }
            if (toneCoeff > 0.0) {
                toneZ[c] += toneCoeff * (x - toneZ[c]);
                x = toneZ[c] + cfg.toneHighGain * (x - toneZ[c]);
            }
            if (lowCoeff > 0.0) {
                lowZ[c] += lowCoeff * (x - lowZ[c]);
                x = cfg.toneLowGain * lowZ[c] + (x - lowZ[c]);
            }
            mix[c] = x;
        }

        if (!dl.empty()) {
            double det = 0.0;
            for (std::size_t c = 0; c < chans; ++c) det = std::max(det, std::fabs(mix[c]));
            limEnv = std::max(det, limEnv * limRel);
            const double target = limEnv > cfg.limiterCeiling ? cfg.limiterCeiling / limEnv : 1.0;
            limG += limAtk * (target - limG);
            for (std::size_t c = 0; c < chans; ++c) {
                const double s = dl[c][dlIdx];
                dl[c][dlIdx] = mix[c];
                mix[c] = s * limG;
            }
            dlIdx = (dlIdx + 1) % look;
        }

        for (std::size_t c = 0; c < chans; ++c) {
            double v = mix[c];
            switch (cfg.clipMode) {
                case ClipMode::Hard:      v = std::clamp(v, -1.0, 1.0); break;
                case ClipMode::SoftClip:  v = synth_detail::softClip(v); break;
                case ClipMode::Lookahead: v = std::clamp(v, -cfg.limiterCeiling, cfg.limiterCeiling); break;
            }
            sample_codec::encode(out.sampleType(), v, frame.data() + c * sampleSize);
        }
        out.append_frame(frame.data());
    }
}

// 和弦序列渲染：展开为多声部后交由 renderSong 混音。
inline void renderSteps(const std::vector<Step>& steps,
                        AudioDataBuffer& out,
                        const SynthConfig& cfg) {
    renderSong(songFromSteps(steps, out.channels()), out, cfg);
}
