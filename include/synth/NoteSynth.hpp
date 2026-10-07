#pragma once

#include "wav/AudioData.hpp"
#include "synth/Chord.hpp"
#include "synth/Effect.hpp"
#include "synth/Envelope.hpp"
#include "synth/Melody.hpp"
#include "synth/Note.hpp"
#include "synth/Timbre.hpp"
#include "wav/SampleCodec.hpp"

#include <algorithm>
#include <array>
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
    std::vector<Effect> bus        = {};      // 总线效果链（send/return 并联）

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

// 缓入缓出 S 曲线（变化率渐大后渐小）：c=1 线性；c>1 两端更缓、中间更陡
inline double easeShape(double k, double c) {
    if (c == 1.0) return k;
    k = std::clamp(k, 0.0, 1.0);
    const double e = std::max(1e-6, c);
    const double a = std::pow(k, e);
    const double b = std::pow(1.0 - k, e);
    return a / (a + b);
}

// 齐奏失谐：把 [−cents, +cents] 均分到 unison 个副本（unison=1 → {1.0}）
inline std::vector<double> detuneFactors(int unison, float cents) {
    unison = std::max(1, unison);
    std::vector<double> f(static_cast<std::size_t>(unison), 1.0);
    if (unison > 1 && cents != 0.0f) {
        for (int i = 0; i < unison; ++i) {
            const double t = 2.0 * static_cast<double>(i) / static_cast<double>(unison - 1) - 1.0;
            f[i] = std::pow(2.0, t * static_cast<double>(cents) / 1200.0);
        }
    }
    return f;
}

// 噪声层状态（每活动音符独立）
struct NoiseState {
    uint32_t seed = 0x9e3779b9u;
    double   z1 = 0.0, z2 = 0.0, z3 = 0.0;   // 粉噪滤波状态
    double   brown = 0.0;                     // 棕噪积分状态

    // 生成一个噪声样本，标称约 [-1, 1]
    inline double sample(NoiseColor color) {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        const double w = static_cast<double>(static_cast<int32_t>(seed)) * (1.0 / 2147483648.0);
        switch (color) {
            case NoiseColor::Pink:
                z1 = 0.99765 * z1 + w * 0.0990460;
                z2 = 0.96300 * z2 + w * 0.2965164;
                z3 = 0.57000 * z3 + w * 1.0526913;
                return (z1 + z2 + z3 + w * 0.1848) * 0.20;
            case NoiseColor::Brown:
                brown = (brown + 0.02 * w) / 1.02;
                return brown * 6.0;
            case NoiseColor::White:
            default:
                return w;
        }
    }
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

} // namespace synth_detail

// 四段 ADSR 求值，t ∈ [0, duration]，返回 [0, 1]
inline double envelopeAt(double t, double duration, const AdsrConfig& cfg) {
    if (duration <= 0.0) return 0.0;

    const double attack  = std::max(0.0, cfg.attack);
    const double decay   = std::max(0.0, cfg.decay);
    const double sustain = std::clamp(cfg.sustain, 0.0, 1.0);
    const double release = std::max(0.0, cfg.release);

    // 先分配起音、衰减，剩余才给 release：保证短音也有完整起音，
    // 避免 release >= 时长时把起音挤掉、音符从 sustain 突入产生爆音（瞬态 click）。
    const double a = std::min(attack, duration);
    const double d = std::min(decay, duration - a);
    const double r = std::min(release, duration - a - d);
    const double plateau = duration - a - d - r;

    if (t < a) {
        const double k = a > 0.0 ? t / a : 1.0;
        return synth_detail::easeShape(k, cfg.attackCurve);
    }
    if (t < a + d) {
        const double k = d > 0.0 ? (t - a) / d : 1.0;
        const double kk = (cfg.decayCurve == 1.0) ? k : std::pow(k, std::max(1e-6, cfg.decayCurve));
        return 1.0 - (1.0 - sustain) * kk;
    }
    if (t < a + d + plateau) {
        return sustain;
    }
    if (r > 0.0) {
        const double k = (duration - t) / r;
        return sustain * synth_detail::easeShape(k, cfg.releaseCurve);
    }
    return 0.0;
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

    // 事件化复音：一条 Track 是一组可重叠的 NoteEvent；每帧维护"活动音符池"
    struct PartialOsc {
        double     ratio = 1.0;
        float      amp = 1.0f;
        bool       hasEnv = false;
        AdsrConfig env;
        double     decayRate  = 0.0;  // 谱演化慢段：(r^d - 1)/tau0；0=不额外衰减
        double     decayRate2 = 0.0;  // 快段：(r^dF - 1)/tauF；0=不启用
        double     decayMix2  = 0.0;  // 快段权重 [0,1]
    };
    struct EventSeg {
        uint64_t   start = 0, end = 0;
        double     step = 0.0;                 // 每采样周期数
        bool       silent = true;
        double     gain = 1.0;
        int        band = 0;                   // 八度，用于选带限波表
        int        timbreId = 0;               // 事件音色在音色库中的索引
        double     pan = 0.5, width = 1.0;
        bool       useHp = false, useLp = false;
        synth_detail::Biquad hp, lp;           // 系数模板（状态为 0）
        AdsrConfig env;
        LayerKind              coreKind = LayerKind::Wavetable;   // 核层合成方式
        std::vector<double>    detune;                            // 每齐奏副本的频率倍率
        float                  noise = 0.0f;                      // 噪声层混合量
        NoiseColor             noiseColor = NoiseColor::White;
        uint32_t               seed = 0x9e3779b9u;                // 噪声 RNG 种子
        std::vector<PartialOsc> addOsc;                           // 加性核（已剔除超 Nyquist）
        double                  addNorm = 1.0;                    // 加性核归一化
        double                  vibHz = 0.0;                      // 音高颤音
        double                  vibCents = 0.0;
        double                  vibDelay = 0.0;
    };
    struct Active {
        const EventSeg*      seg = nullptr;
        std::vector<double>  phase;            // 每个齐奏副本一个相位
        synth_detail::Biquad hp, lp;           // 每活动音符独立状态
        synth_detail::NoiseState nz;           // 噪声层状态
    };
    struct Voice {
        const Track*                                    track = nullptr;
        std::vector<EventSeg>                           segs;   // 按起点升序
        std::size_t                                     next = 0;
        std::vector<Active>                             active;
        std::vector<std::vector<Layer>>                 layerSets;  // 每个音色解析出的层
        std::vector<std::array<std::vector<float>, 10>> banks;  // 每个音色的 10 张带限表
    };

    const auto timbreEq = [](const Timbre& a, const Timbre& b) {
        if (a.wave != b.wave || a.partials != b.partials || a.custom.size() != b.custom.size()) return false;
        for (std::size_t i = 0; i < a.custom.size(); ++i) {
            if (a.custom[i].ratio != b.custom[i].ratio || a.custom[i].amp != b.custom[i].amp) return false;
        }
        return true;
    };

    std::vector<Voice> voices;
    voices.reserve(song.tracks.size());
    uint64_t maxFrames = 0;

    for (std::size_t ti = 0; ti < song.tracks.size(); ++ti) {
        const Track& t = song.tracks[ti];

        std::vector<NoteEvent> events = t.events.empty()
            ? synth_event::eventsFromNotes(t.notes)
            : t.events;
        events = synth_event::sortedByStart(std::move(events));

        Voice vp;
        vp.track = &t;

        // 该轨用到的音色集合（轨默认 + 逐事件覆盖），及其解析出的层
        const Timbre dflt = t.timbre ? *t.timbre : cfg.timbre;
        std::vector<Timbre> timbres{dflt};
        vp.layerSets.push_back(synth_timbre::resolveLayers(dflt));
        const auto timbreIdOf = [&](const std::optional<Timbre>& ot) -> int {
            if (!ot) return 0;
            for (std::size_t i = 0; i < timbres.size(); ++i)
                if (timbreEq(timbres[i], *ot)) return static_cast<int>(i);
            timbres.push_back(*ot);
            vp.layerSets.push_back(synth_timbre::resolveLayers(*ot));
            return static_cast<int>(timbres.size()) - 1;
        };

        uint32_t idx = 0;
        for (const auto& e : events) {
            const double dur = e.duration;
            if (!(dur > 0.0)) continue;   // 零/负时长跳过，且不计入抖动序号

            double jitter = 0.0;
            if (cfg.humanize > 0.0) {
                const double r = static_cast<double>(synth_detail::hash32(
                    static_cast<uint32_t>(ti) * 2654435761u + idx * 40503u) & 0xFFFFu) / 65535.0;
                jitter = std::min(cfg.humanize * r, dur * 0.9);
            }
            ++idx;

            EventSeg s;
            s.start = static_cast<uint64_t>(std::llround((e.start + t.offset + jitter) * rate));
            s.end   = static_cast<uint64_t>(std::llround((e.start + dur + t.offset) * rate));
            if (s.end < s.start) s.end = s.start;

            const double f0 = note_frequency_fast(e.note);
            s.silent   = (e.note == Note::Rest) || !(f0 > 0.0);
            s.step     = f0 / rate;
            s.gain     = e.gain;
            s.band     = s.silent ? 0 : std::min(9, static_cast<int>(e.note) / 12);
            s.timbreId = timbreIdOf(e.timbre);
            s.pan      = e.pan ? *e.pan : t.pan;
            s.width    = t.width;
            if (t.highpass > 0.0) { s.hp = synth_detail::designHighpass(t.highpass, t.highpassQ, rate); s.useHp = true; }
            if (t.lowpass  > 0.0) { s.lp = synth_detail::designLowpass(t.lowpass, t.lowpassQ, rate);   s.useLp = true; }
            const std::optional<AdsrConfig> ov = e.envelope ? e.envelope : t.envelope;
            s.env = effectiveEnvelope(cfg, ov, dur);

            // 核层：合成方式 + 齐奏失谐倍率（每副本一个相位）
            const Layer& core = vp.layerSets[s.timbreId][0];
            s.coreKind = core.kind;
            s.detune   = synth_detail::detuneFactors(core.unison, core.detuneCents);
            for (const auto& L : vp.layerSets[s.timbreId]) {
                if (L.kind == LayerKind::Noise) { s.noise = L.noise; s.noiseColor = L.noiseColor; }
            }
            s.vibHz    = core.vibratoHz;
            s.vibCents = core.vibratoCents;
            s.vibDelay = core.vibratoDelay;
            s.seed = synth_detail::hash32(static_cast<uint32_t>(ti) * 2246822519u
                                          + idx * 3266489917u + 0x9e3779b9u);

            // 加性核：逐分音剔除超 Nyquist、按幅度和归一化，并带逐分音谱演化
            if (s.coreKind == LayerKind::Additive) {
                const double tau0 = core.spectralDecayTime > 0.0 ? core.spectralDecayTime : 1.0;
                const double d    = core.spectralDecay;
                const double tauF = core.spectralDecayFastTime > 0.0 ? core.spectralDecayFastTime : 0.25;
                const double dF   = core.spectralDecayFast;
                const double mixF = std::clamp(core.spectralDecayFastMix, 0.0, 1.0);
                double sum = 0.0;
                for (const auto& p : core.partials) {
                    if (p.ratio * f0 > 0.45 * rate) continue;
                    PartialOsc po;
                    po.ratio  = p.ratio;
                    po.amp    = p.amp;
                    po.hasEnv = static_cast<bool>(p.env);
                    if (po.hasEnv) po.env = *p.env;
                    po.decayRate  = (d  > 0.0 && p.ratio > 1.0)
                        ? (std::pow(p.ratio, d) - 1.0) / tau0 : 0.0;
                    po.decayRate2 = (dF > 0.0 && p.ratio > 1.0)
                        ? (std::pow(p.ratio, dF) - 1.0) / tauF : 0.0;
                    po.decayMix2  = mixF;
                    s.addOsc.push_back(po);
                    sum += std::fabs(static_cast<double>(p.amp));
                }
                if (sum > 0.0) s.addNorm = 1.0 / sum;
                else           s.silent = true;
            }

            maxFrames = std::max(maxFrames, s.end);
            vp.segs.push_back(s);
        }

        // 逐音色、逐八度生成带限波表
        vp.banks.resize(timbres.size());
        for (std::size_t i = 0; i < timbres.size(); ++i) {
            for (int b = 0; b < 10; ++b) {
                const double fHigh = 440.0 * std::pow(2.0, (12.0 * b + 11.0 - 69.0) / 12.0);
                const int cap = std::max(1, static_cast<int>(std::floor(0.45 * rate / fHigh)));
                vp.banks[i][b] = synth_timbre::buildWavetableCapped(timbres[i], cap);
            }
        }

        voices.push_back(std::move(vp));
    }

    // 总线效果（send/return 并联）：按各效果尾音长度延长输出
    std::vector<EffectProcessor> effects;
    effects.reserve(cfg.bus.size());
    double tailSec = 0.0;
    for (const auto& e : cfg.bus) {
        EffectProcessor pe; pe.init(rate, e);
        tailSec = std::max(tailSec, pe.tailSeconds());
        effects.push_back(std::move(pe));
    }
    tailSec = std::min(tailSec, 60.0);
    const uint64_t totalFrames = maxFrames + static_cast<uint64_t>(std::llround(tailSec * rate));
    std::vector<std::vector<double>> sendBus(effects.size(), std::vector<double>(chans, 0.0));

    out.reserve(out.byteSize() + static_cast<std::size_t>(totalFrames) * out.frameSize());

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

    // 逐轨 send：把某轨的（声像后）信号按 sends[i] 累加到效果 i 的输入总线
    const auto addSends = [&](std::size_t ch, double val, const Track* tr) {
        if (effects.empty() || ch >= chans) return;
        const auto& snd = tr->sends;
        const std::size_t n = std::min(snd.size(), sendBus.size());
        for (std::size_t i = 0; i < n; ++i) sendBus[i][ch] += val * static_cast<double>(snd[i]);
    };

    for (uint64_t f = 0; f < totalFrames; ++f) {
        std::fill(mix.begin(), mix.end(), 0.0);
        for (auto& b : sendBus) std::fill(b.begin(), b.end(), 0.0);
        int activeCount = 0;

        for (auto& vp : voices) {
            // 激活到达起点的事件（每事件独立相位/滤波状态）
            while (vp.next < vp.segs.size() && vp.segs[vp.next].start <= f) {
                const EventSeg& s = vp.segs[vp.next];
                Active a;
                a.seg   = &s;
                const std::size_t nph = (s.coreKind == LayerKind::Additive)
                    ? s.detune.size() * s.addOsc.size()
                    : s.detune.size();
                a.phase.assign(nph, 0.0);
                a.hp    = s.hp;
                a.lp    = s.lp;
                a.nz.seed = s.seed | 1u;
                vp.active.push_back(std::move(a));
                ++vp.next;
            }
            // 释放已结束的事件
            for (auto it = vp.active.begin(); it != vp.active.end();) {
                if (f >= it->seg->end) it = vp.active.erase(it);
                else ++it;
            }
            for (auto& an : vp.active) {
                const EventSeg& s = *an.seg;
                if (s.silent) continue;
                ++activeCount;

                const double dur    = static_cast<double>(s.end - s.start) / rate;
                const double localT = static_cast<double>(f - s.start) / rate;
                // 音高颤音（LFO）：延迟后约 0.3s 渐入
                double vib = 1.0;
                if (s.vibCents != 0.0 && s.vibHz > 0.0) {
                    const double ramp = std::clamp((localT - s.vibDelay) / 0.3, 0.0, 1.0);
                    if (ramp > 0.0) {
                        vib = std::pow(2.0, s.vibCents * ramp
                              * std::sin(synth_timbre::kTwoPi * s.vibHz * localT) / 1200.0);
                    }
                }

                double osc = 0.0;
                if (s.coreKind == LayerKind::Additive) {
                    const std::size_t P = s.addOsc.size();
                    const std::size_t U = s.detune.size();
                    for (std::size_t u = 0; u < U; ++u) {
                        for (std::size_t p = 0; p < P; ++p) {
                            const std::size_t k = u * P + p;
                            const PartialOsc& po = s.addOsc[p];
                            double g = 1.0;
                            if (po.hasEnv) {
                                g = envelopeAt(localT, dur, po.env);
                            } else {
                                const bool slow = po.decayRate  > 0.0;
                                const bool fast = po.decayRate2 > 0.0 && po.decayMix2 > 0.0;
                                if (slow && fast)
                                    g = (1.0 - po.decayMix2) * std::exp(-localT * po.decayRate)
                                      + po.decayMix2 * std::exp(-localT * po.decayRate2);
                                else if (slow) g = std::exp(-localT * po.decayRate);
                                else if (fast) g = std::exp(-localT * po.decayRate2);
                            }
                            osc += static_cast<double>(po.amp) * g
                                 * std::sin(synth_timbre::kTwoPi * an.phase[k]);
                            const double ph = an.phase[k] + s.step * vib * s.detune[u] * po.ratio;
                            an.phase[k] = ph - std::floor(ph);
                        }
                    }
                    if (U > 1) osc /= static_cast<double>(U);   // 与波表路径一致：齐奏取平均
                    osc *= s.addNorm;
                } else {
                    const auto& tbl = vp.banks[s.timbreId][s.band];
                    const std::size_t ncp = an.phase.size();
                    for (std::size_t u = 0; u < ncp; ++u) {
                        osc += synth_timbre::wavetableRead(tbl, an.phase[u]);
                        const double p = an.phase[u] + s.step * vib * s.detune[u];
                        an.phase[u] = p - std::floor(p);
                    }
                    if (ncp > 1) osc /= static_cast<double>(ncp);
                }
                double src = osc;
                if (s.noise > 0.0f) src += s.noise * an.nz.sample(s.noiseColor);
                double v = src * envelopeAt(localT, dur, s.env) * cfg.amplitude * s.gain;

                // 逐轨二阶滤波（逐事件状态；系数相同，LTI 等价）
                if (s.useHp) v = an.hp.process(v);
                if (s.useLp) v = an.lp.process(v);

                const auto& channels = vp.track->channels;
                const auto& gains    = vp.track->gains;
                if (channels.empty()) {
                    if (chans == 1) {
                        mix[0] += v;
                        addSends(0, v, vp.track);
                    } else {
                        const double ang = s.pan * (synth_detail::kPi * 0.5);
                        const double l0 = std::cos(ang), r0 = std::sin(ang);
                        const double mid = 0.5 * (l0 + r0), side = 0.5 * (l0 - r0);
                        const double l = mid + s.width * side;
                        const double r = mid - s.width * side;
                        mix[0] += v * l;
                        mix[1] += v * r;
                        addSends(0, v * l, vp.track);
                        addSends(1, v * r, vp.track);
                        for (std::size_t c = 2; c < chans; ++c) {
                            mix[c] += v * 0.5 * (l + r);
                            addSends(c, v * 0.5 * (l + r), vp.track);
                        }
                    }
                } else {
                    for (std::size_t k = 0; k < channels.size(); ++k) {
                        const std::size_t c = channels[k];
                        if (c >= chans) continue;
                        const double g = (k < gains.size()) ? gains[k] : 1.0;
                        mix[c] += v * g;
                        addSends(c, v * g, vp.track);
                    }
                }
            }
        }

        if (!effects.empty()) {
            for (std::size_t i = 0; i < effects.size(); ++i) {
                auto& b = sendBus[i];
                effects[i].processFrame(b.data(), chans);
                mix[0] += b[0];
                if (chans > 1) mix[1] += b[1];
            }
        }

        if (cfg.autoGain) {
            const double target = 1.0 / std::sqrt(static_cast<double>(std::max(1, activeCount)));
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
