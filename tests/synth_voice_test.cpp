#include "synth/NoteSynth.hpp"
#include "synth/Timbre.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

// 波表中第 k 次谐波的幅度（近似）
static double harmonicMag(const std::vector<float>& table, int k) {
    const std::size_t n = table.size() - 1;
    double re = 0.0, im = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double a = 2.0 * 3.14159265358979323846 * k * static_cast<double>(i) / static_cast<double>(n);
        re += table[i] * std::cos(a);
        im -= table[i] * std::sin(a);
    }
    return 2.0 * std::sqrt(re * re + im * im) / static_cast<double>(n);
}

// 渲染单声道样本为 double 序列
static std::vector<double> renderMonoSamples(const Track& track, const SynthConfig& cfg) {
    Song s; s.tracks = {track};
    AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
    renderSong(s, buf, cfg);
    std::vector<double> out;
    const std::size_t ss = buf.bytesPerSample();
    for (std::size_t off = 0; off + ss <= buf.byteSize(); off += ss) {
        out.push_back(sample_codec::decode(buf.sampleType(), buf.data() + off));
    }
    return out;
}

// 任意频率的加窗 DFT 幅度
static double magAt(const std::vector<double>& x, double sr, double f) {
    if (x.size() < 8) return 0.0;
    const double n = static_cast<double>(x.size());
    double re = 0.0, im = 0.0, sw = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double win = 0.5 - 0.5 * std::cos(6.28318530717958647692 * static_cast<double>(i) / (n - 1.0));
        const double a = 6.28318530717958647692 * f * static_cast<double>(i) / sr;
        re += x[i] * win * std::cos(a);
        im += x[i] * win * std::sin(a);
        sw += win;
    }
    return sw > 0.0 ? 2.0 * std::sqrt(re * re + im * im) / sw : 0.0;
}

// 取 [t0, t1) 秒的子段
static std::vector<double> sliceSec(const std::vector<double>& x, double sr, double t0, double t1) {
    const std::size_t a = static_cast<std::size_t>(t0 * sr);
    const std::size_t b = std::min(x.size(), static_cast<std::size_t>(t1 * sr));
    if (a >= b) return {};
    return std::vector<double>(x.begin() + a, x.begin() + b);
}

int main() {
    // 正弦：只有基频
    {
        Timbre sine;   // 默认 Sine
        const std::vector<float> t = synth_timbre::buildWavetable(sine);
        check(harmonicMag(t, 1) > 0.9, "sine fundamental present");
        check(harmonicMag(t, 2) < 0.02, "sine has no 2nd harmonic");
        check(harmonicMag(t, 3) < 0.02, "sine has no 3rd harmonic");
    }

    // 三角波：奇次谐波，幅度按 1/k²，偶次≈0
    {
        Timbre tri;
        tri.wave = Wave::Triangle;
        tri.partials = 15;
        const std::vector<float> t = synth_timbre::buildWavetable(tri);
        const double m1 = harmonicMag(t, 1);
        const double m2 = harmonicMag(t, 2);
        const double m3 = harmonicMag(t, 3);
        check(m1 > 0.5, "triangle fundamental present");
        check(m2 < 0.02, "triangle has no even harmonics");
        check(std::fabs(m3 - m1 / 9.0) < 0.02, "triangle 3rd harmonic is ~1/9 of fundamental");
    }

    // 锯齿：各次谐波按 1/k 递减
    {
        Timbre saw;
        saw.wave = Wave::Saw;
        saw.partials = 12;
        const std::vector<float> t = synth_timbre::buildWavetable(saw);
        const double m1 = harmonicMag(t, 1);
        const double m2 = harmonicMag(t, 2);
        check(m2 > 0.05, "saw has 2nd harmonic");
        check(std::fabs(m2 - m1 / 2.0) < 0.05, "saw 2nd harmonic is ~1/2 of fundamental");
    }

    // 波表读取端点
    {
        Timbre saw;
        saw.wave = Wave::Saw;
        saw.partials = 8;
        const std::vector<float> t = synth_timbre::buildWavetable(saw);
        check(std::fabs(synth_timbre::wavetableRead(t, 0.0) - t[0]) < 1e-6, "wavetable read at phase 0");
        const std::size_t n = t.size() - 1;
        check(std::fabs(synth_timbre::wavetableRead(t, 0.5) - t[n / 2]) < 1e-4, "wavetable read at phase 0.5");
    }

    // 音色不同 -> 渲染结果不同，且都有界
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;

        Track sineT;
        sineT.notes = {{Note::A4, 0.25}};

        Track sawT;
        Timbre saw;
        saw.wave = Wave::Saw;
        saw.partials = 12;
        sawT.timbre = saw;
        sawT.notes = {{Note::A4, 0.25}};

        Song sineSong; sineSong.tracks = {sineT};
        Song sawSong;  sawSong.tracks  = {sawT};

        AudioDataBuffer a(SampleType::S16, 1, cfg.sampleRate);
        AudioDataBuffer b(SampleType::S16, 1, cfg.sampleRate);
        renderSong(sineSong, a, cfg);
        renderSong(sawSong, b, cfg);

        check(a.byteSize() == b.byteSize() && a.byteSize() > 0, "same length");
        long diff = 0;
        for (std::size_t i = 0; i < a.byteSize(); ++i) {
            diff += std::abs(static_cast<int>(a.data()[i]) - static_cast<int>(b.data()[i]));
        }
        check(diff > 0, "distinct timbres render differently");
    }

    // 每轨包络覆盖
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;
        cfg.envelope.attack = 0.005;

        AdsrConfig slow;
        slow.attack = 0.2;
        slow.sustain = 0.3;

        std::optional<AdsrConfig> ov = slow;
        const AdsrConfig eff = effectiveEnvelope(cfg, ov, 1.0);
        check(std::fabs(eff.attack - 0.2) < 1e-12 && std::fabs(eff.sustain - 0.3) < 1e-12,
              "track envelope override applied");

        const AdsrConfig base = effectiveEnvelope(cfg, {}, 1.0);
        check(std::fabs(base.attack - cfg.envelope.attack) < 1e-12, "global envelope fallback");

        Track plainT;
        plainT.notes = {{Note::A4, 0.4}};

        Track slowT;
        slowT.envelope = slow;
        slowT.notes = {{Note::A4, 0.4}};

        Song plainSong; plainSong.tracks = {plainT};
        Song slowSong;  slowSong.tracks  = {slowT};

        AudioDataBuffer a(SampleType::S16, 1, cfg.sampleRate);
        AudioDataBuffer b(SampleType::S16, 1, cfg.sampleRate);
        renderSong(plainSong, a, cfg);
        renderSong(slowSong, b, cfg);

        long diff = 0;
        for (std::size_t i = 0; i < a.byteSize(); ++i) {
            diff += std::abs(static_cast<int>(a.data()[i]) - static_cast<int>(b.data()[i]));
        }
        check(diff > 0, "envelope override changes render");
    }

    // 每轨滤波：低通衰减高音，高通衰减低音
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;

        auto renderOne = [&](const Track& track) {
            Song s; s.tracks = {track};
            AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
            renderSong(s, buf, cfg);
            return buf;
        };
        auto rmsOf = [](const AudioDataBuffer& b) {
            const std::size_t ss = b.bytesPerSample();
            double acc = 0.0; std::size_t n = 0;
            for (std::size_t off = 0; off + ss <= b.byteSize(); off += ss) {
                const double v = sample_codec::decode(b.sampleType(), b.data() + off);
                acc += v * v; ++n;
            }
            return n ? std::sqrt(acc / static_cast<double>(n)) : 0.0;
        };

        Track hi;   hi.notes   = {{Note::A5, 0.4}};
        Track hiLp; hiLp.notes = {{Note::A5, 0.4}}; hiLp.lowpass = 300.0;
        check(rmsOf(renderOne(hiLp)) < 0.7 * rmsOf(renderOne(hi)), "lowpass attenuates highs");

        Track lo;   lo.notes   = {{Note::A2, 0.4}};
        Track loHp; loHp.notes = {{Note::A2, 0.4}}; loHp.highpass = 800.0;
        check(rmsOf(renderOne(loHp)) < 0.7 * rmsOf(renderOne(lo)), "highpass attenuates lows");
    }

    // 等功率声像与宽度
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;

        auto rmsLR = [](const AudioDataBuffer& b, double& l, double& r) {
            l = 0.0; r = 0.0; std::size_t n = 0;
            for (std::size_t f = 0; f < b.frames(); ++f) {
                const std::size_t base = f * b.channels();
                const double vl = sample_codec::decode(b.sampleType(), b.data() + base * b.bytesPerSample());
                double vr = 0.0;
                if (b.channels() > 1) {
                    vr = sample_codec::decode(b.sampleType(), b.data() + (base + 1) * b.bytesPerSample());
                }
                l += vl * vl; r += vr * vr; ++n;
            }
            if (n) { l = std::sqrt(l / n); r = std::sqrt(r / n); }
        };
        auto renderPan = [&](double pan, double width) {
            Track t; t.notes = {{Note::A4, 0.4}}; t.pan = pan; t.width = width;
            Song s; s.tracks = {t};
            AudioDataBuffer buf(SampleType::S16, 2, cfg.sampleRate);
            renderSong(s, buf, cfg);
            return buf;
        };

        double l = 0.0, r = 0.0;
        rmsLR(renderPan(0.0, 1.0), l, r); check(l > 0.1 && r < 0.02, "pan hard left");
        rmsLR(renderPan(1.0, 1.0), l, r); check(r > 0.1 && l < 0.02, "pan hard right");
        rmsLR(renderPan(0.5, 1.0), l, r); check(std::fabs(l - r) < 0.02, "pan center balanced");
        rmsLR(renderPan(0.0, 0.0), l, r); check(std::fabs(l - r) < 0.02, "width 0 collapses to mono");
    }

    // 每轨延迟（strum）与 humanize
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;

        auto firstOnset = [](const AudioDataBuffer& b) -> long {
            const std::size_t ss = b.bytesPerSample();
            for (std::size_t off = 0; off + ss <= b.byteSize(); off += ss) {
                const double v = sample_codec::decode(b.sampleType(), b.data() + off);
                if (std::fabs(v) > 0.01) return static_cast<long>(off / ss);
            }
            return -1;
        };
        auto renderMono = [&](const Track& t, double humanize) {
            Song s; s.tracks = {t};
            AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
            SynthConfig c = cfg; c.humanize = humanize;
            renderSong(s, buf, c);
            return buf;
        };

        Track t; t.notes = {{Note::A4, 0.4}};
        const long base = firstOnset(renderMono(t, 0.0));
        Track shifted = t; shifted.offset = 0.05;
        const long later = firstOnset(renderMono(shifted, 0.0));
        check(later - base >= 350 && later - base <= 450, "track offset shifts onset by ~50ms");

        Track multi; multi.notes = {{Note::A4, 0.2}, {Note::B4, 0.2}, {Note::C5, 0.2}};
        const AudioDataBuffer flat = renderMono(multi, 0.0);
        const AudioDataBuffer hum  = renderMono(multi, 0.02);
        long diff = 0;
        for (std::size_t i = 0; i < flat.byteSize(); ++i) {
            diff += std::abs(static_cast<int>(flat.data()[i]) - static_cast<int>(hum.data()[i]));
        }
        check(diff > 0, "humanize changes render");
    }

    // 平滑自动增益：并发声部多时降低峰值
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;

        auto renderAG = [&](bool ag) {
            Song s;
            for (int i = 0; i < 4; ++i) {
                Track t; t.notes = {{Note::A4, 0.3}};
                s.tracks.push_back(t);
            }
            AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
            SynthConfig c = cfg; c.autoGain = ag;
            renderSong(s, buf, c);
            return buf;
        };
        auto peakOf = [](const AudioDataBuffer& b) {
            const std::size_t ss = b.bytesPerSample();
            double p = 0.0;
            for (std::size_t off = 0; off + ss <= b.byteSize(); off += ss) {
                p = std::max(p, std::fabs(sample_codec::decode(b.sampleType(), b.data() + off)));
            }
            return p;
        };

        check(peakOf(renderAG(true)) < peakOf(renderAG(false)), "autoGain reduces peak at high density");
        check(peakOf(renderAG(true)) <= 1.0, "autoGain output bounded");
    }

    // 立体声纵深（Haas）：居中信号被解相关，L≠R
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;

        auto renderSpread = [&](double spread) {
            Track t; t.notes = {{Note::A4, 0.5}};   // pan=0.5, width=1 -> 居中
            Song s; s.tracks = {t};
            AudioDataBuffer buf(SampleType::S16, 2, cfg.sampleRate);
            SynthConfig c = cfg; c.stereoSpread = spread;
            renderSong(s, buf, c);
            return buf;
        };
        auto sumLR = [](const AudioDataBuffer& b) {
            const std::size_t ss = b.bytesPerSample();
            double d = 0.0;
            for (std::size_t f = 0; f < b.frames(); ++f) {
                const std::size_t base = f * b.channels() * ss;
                const double l = sample_codec::decode(b.sampleType(), b.data() + base);
                const double r = sample_codec::decode(b.sampleType(), b.data() + base + ss);
                d += std::fabs(l - r);
            }
            return d;
        };

        check(sumLR(renderSpread(0.0)) < 1e-6, "no spread keeps L==R");
        check(sumLR(renderSpread(0.8)) > 1.0, "Haas spread decorrelates L/R");
    }

    // 逐八度带限：超过上限的谐波被去除
    {
        Timbre saw;
        saw.wave = Wave::Saw;
        saw.partials = 16;

        const std::vector<float> hi = synth_timbre::buildWavetableCapped(saw, 5);
        check(harmonicMag(hi, 5) > 0.01, "band-limit keeps up to the cap");
        check(harmonicMag(hi, 6) < 0.005, "band-limit drops harmonics above the cap");

        const std::vector<float> full = synth_timbre::buildWavetableCapped(saw, 16);
        check(harmonicMag(full, 12) > 0.001, "wide cap keeps high harmonics");
    }

    // 总线高频搁架：增益越低，高频越少
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;   // 隔离搁架的作用

        Timbre saw; saw.wave = Wave::Saw; saw.partials = 12;

        auto renderTone = [&](double gain) {
            Track t; t.notes = {{Note::A5, 0.4}}; t.timbre = saw;
            Song s; s.tracks = {t};
            AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
            SynthConfig c = cfg; c.toneHigh = 2000.0; c.toneHighGain = gain;
            renderSong(s, buf, c);
            return buf;
        };
        auto hf = [](const AudioDataBuffer& b) {
            const std::size_t ss = b.bytesPerSample();
            double prev = 0.0, acc = 0.0; bool first = true;
            for (std::size_t off = 0; off + ss <= b.byteSize(); off += ss) {
                const double v = sample_codec::decode(b.sampleType(), b.data() + off);
                if (!first) { const double d = v - prev; acc += d * d; }
                prev = v; first = false;
            }
            return acc;
        };

        check(hf(renderTone(0.3)) < hf(renderTone(1.0)), "high-shelf reduces high frequency content");
    }

    // 柔和锯齿比普通锯齿的高次谐波更少
    {
        Timbre saw;    saw.wave = Wave::Saw;     saw.partials = 16;
        Timbre soft;   soft.wave = Wave::SawSoft; soft.partials = 16;
        const std::vector<float> a = synth_timbre::buildWavetable(saw);
        const std::vector<float> b = synth_timbre::buildWavetable(soft);
        const double ratioA = harmonicMag(a, 8) / std::max(1e-9, harmonicMag(a, 1));
        const double ratioB = harmonicMag(b, 8) / std::max(1e-9, harmonicMag(b, 1));
        check(ratioB < ratioA, "SawSoft rolls off highs faster than Saw");
    }

    // 二阶 biquad：截止以上衰减更陡
    {
        auto toneRms = [](synth_detail::Biquad bq, double f) {
            const int n = 8000;
            double acc = 0.0;
            for (int i = 0; i < n; ++i) {
                const double x = std::sin(2.0 * 3.14159265358979323846 * f * i / 44100.0);
                const double y = bq.process(x);
                if (i >= n / 2) acc += y * y;
            }
            return std::sqrt(acc / (n / 2));
        };
        const synth_detail::Biquad lp = synth_detail::designLowpass(500.0, 0.707, 44100.0);
        check(toneRms(lp, 200.0) > 0.6,  "biquad lowpass passes below cutoff");
        check(toneRms(lp, 2000.0) < 0.1, "biquad lowpass attenuates above cutoff");
    }

    // 前瞻限幅：峰值被压到天花板；软削波仍可选
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 1.0;

        auto renderL = [&](ClipMode mode) {
            Song s;
            for (int i = 0; i < 4; ++i) {
                Track t; t.notes = {{Note::A4, 0.3}};
                s.tracks.push_back(t);
            }
            AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
            SynthConfig c = cfg; c.clipMode = mode; c.limiterCeiling = 0.8;
            renderSong(s, buf, c);
            return buf;
        };
        auto peakOf = [](const AudioDataBuffer& b) {
            const std::size_t ss = b.bytesPerSample();
            double p = 0.0;
            for (std::size_t off = 0; off + ss <= b.byteSize(); off += ss) {
                p = std::max(p, std::fabs(sample_codec::decode(b.sampleType(), b.data() + off)));
            }
            return p;
        };

        check(peakOf(renderL(ClipMode::Lookahead)) <= 0.82, "lookahead limiter holds the ceiling");
        check(peakOf(renderL(ClipMode::SoftClip)) <= 1.0, "soft-clip mode still available");
    }

    // 总线低频搁架：增益越低，低频越少
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;
        cfg.toneHigh = 0.0;    // 隔离低频搁架
        cfg.dcBlock = false;

        auto renderLow = [&](double gain) {
            Track t; t.notes = {{Note::A2, 0.4}};
            Song s; s.tracks = {t};
            AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
            SynthConfig c = cfg; c.toneLow = 200.0; c.toneLowGain = gain;
            renderSong(s, buf, c);
            return buf;
        };
        auto rms = [](const AudioDataBuffer& b) {
            const std::size_t ss = b.bytesPerSample();
            double acc = 0.0; std::size_t n = 0;
            for (std::size_t off = 0; off + ss <= b.byteSize(); off += ss) {
                const double v = sample_codec::decode(b.sampleType(), b.data() + off);
                acc += v * v; ++n;
            }
            return n ? std::sqrt(acc / static_cast<double>(n)) : 0.0;
        };

        check(rms(renderLow(0.5)) < rms(renderLow(1.0)), "low-shelf reduces low frequency content");
    }

    // 齐奏失谐：改变渲染，且电平不失控
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;

        auto renderU = [&](int unison, float cents) {
            Timbre tb; tb.wave = Wave::Saw; tb.partials = 8;
            tb.unison = unison; tb.detuneCents = cents;
            Track t; t.notes = {{Note::A4, 0.5}}; t.timbre = tb;
            Song s; s.tracks = {t};
            AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
            renderSong(s, buf, cfg);
            return buf;
        };
        const AudioDataBuffer one = renderU(1, 0.0f);
        const AudioDataBuffer det = renderU(3, 15.0f);
        long diff = 0;
        for (std::size_t i = 0; i < one.byteSize(); ++i) {
            diff += std::abs(static_cast<int>(one.data()[i]) - static_cast<int>(det.data()[i]));
        }
        check(diff > 0, "unison detune changes render");

        auto peakOf = [](const AudioDataBuffer& b) {
            const std::size_t ss = b.bytesPerSample();
            double p = 0.0;
            for (std::size_t off = 0; off + ss <= b.byteSize(); off += ss) {
                p = std::max(p, std::fabs(sample_codec::decode(b.sampleType(), b.data() + off)));
            }
            return p;
        };
        check(peakOf(det) <= 1.0, "unison stays bounded");
    }

    // detuneFactors 几何
    {
        const auto f1 = synth_detail::detuneFactors(1, 20.0f);
        check(f1.size() == 1 && f1[0] == 1.0, "single voice no detune");
        const auto f3 = synth_detail::detuneFactors(3, 20.0f);
        check(f3.size() == 3, "three unison copies");
        check(std::fabs(f3[1] - 1.0) < 1e-12, "center copy at unity");
        check(f3[0] < 1.0 && f3[2] > 1.0, "outer copies detuned symmetrically");
        check(std::fabs(f3[0] * f3[2] - 1.0) < 1e-9, "symmetric detune");
    }

    // 噪声层：白/粉/棕 的频谱倾斜（镜像差隔离噪声分量）
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        auto renderN = [&](int color, bool noiseOn) {
            Timbre tb; tb.wave = Wave::Sine;
            if (noiseOn) { tb.noise = 1.0f; tb.noiseColor = static_cast<NoiseColor>(color); }
            Track t; t.notes = {{Note::A4, 1.0}}; t.timbre = tb;
            Song s; s.tracks = {t};
            AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
            renderSong(s, buf, cfg);
            return buf;
        };
        const AudioDataBuffer base = renderN(0, false);
        auto hfRatio = [&](const AudioDataBuffer& full) {
            const std::size_t ss = full.bytesPerSample();
            double e = 0.0, d = 0.0, prev = 0.0; bool first = true;
            for (std::size_t off = 0; off + ss <= base.byteSize() && off + ss <= full.byteSize(); off += ss) {
                const double v = sample_codec::decode(full.sampleType(), full.data() + off)
                               - sample_codec::decode(base.sampleType(), base.data() + off);
                e += v * v;
                if (!first) { const double dd = v - prev; d += dd * dd; }
                prev = v; first = false;
            }
            return e > 0.0 ? d / e : 0.0;
        };
        const double w = hfRatio(renderN(0, true));   // White
        const double p = hfRatio(renderN(1, true));   // Pink
        const double b = hfRatio(renderN(2, true));   // Brown
        check(w > p && p > b, "noise tilt: white > pink > brown");

        long diff = 0;
        const AudioDataBuffer on = renderN(0, true);
        for (std::size_t i = 0; i < base.byteSize(); ++i) {
            diff += std::abs(static_cast<int>(base.data()[i]) - static_cast<int>(on.data()[i]));
        }
        check(diff > 0, "noise layer changes render");
    }

    // 加性（非谐分音）：2.76 倍分音落在对应频率，而非第 2 谐波
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        Timbre tb;
        tb.custom = { {1.0, 1.0f}, {2.76, 0.6f} };
        Track t; t.notes = {{Note::A4, 0.6}}; t.timbre = tb;
        const auto x = renderMonoSamples(t, cfg);

        const double m1   = magAt(x, 44100.0, 440.0);
        const double m276 = magAt(x, 44100.0, 440.0 * 2.76);
        const double m2   = magAt(x, 44100.0, 880.0);
        check(m1 > 0.02, "additive fundamental present");
        check(m276 > 0.3 * m1, "inharmonic 2.76 partial present");
        check(m2 < 0.2 * m1, "non-integer partial does not land on 2nd harmonic");
    }

    // 加性：超过 Nyquist 的分音被剔除
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        Timbre tb;
        tb.custom = { {1.0, 1.0f}, {100.0, 0.5f} };   // 100*440=44000 > 0.45*44100
        Track t; t.notes = {{Note::A4, 0.6}}; t.timbre = tb;
        const auto x = renderMonoSamples(t, cfg);

        const double m1 = magAt(x, 44100.0, 440.0);
        // 44000Hz 会镜像到 100Hz；被剔除则此处应很小
        const double mirror = magAt(x, 44100.0, 100.0);
        check(m1 > 0.02, "kept partial present");
        check(mirror < 0.1 * m1, "partial above Nyquist culled");

        auto peak = [&] {
            double p = 0.0;
            for (double v : x) p = std::max(p, std::fabs(v));
            return p;
        };
        check(peak() <= 1.0, "additive output bounded");
    }

    // 谱演化（spectralDecay）：高次谐波随时间衰减更快
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        Timbre tb;
        tb.custom = { {1.0, 1.0f}, {2.0, 0.8f} };
        tb.spectralDecay = 2.0;
        tb.spectralDecayTime = 0.2;
        Track t; t.notes = {{Note::A4, 1.0}}; t.timbre = tb;
        const auto x = renderMonoSamples(t, cfg);

        const auto early = sliceSec(x, 44100.0, 0.10, 0.30);
        const auto late  = sliceSec(x, 44100.0, 0.70, 0.95);
        const double e1 = magAt(early, 44100.0, 440.0), e2 = magAt(early, 44100.0, 880.0);
        const double l1 = magAt(late, 44100.0, 440.0),  l2 = magAt(late, 44100.0, 880.0);
        check(e1 > 0.0 && l1 > 0.0, "fundamental present early and late");
        check(l2 / std::max(1e-9, l1) < e2 / std::max(1e-9, e1),
              "spectralDecay: 2nd harmonic decays faster than fundamental");
    }

    // 逐分音包络：可让指定高次先衰减
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        Timbre tb;
        Partial p2; p2.ratio = 2.0; p2.amp = 0.9f;
        AdsrConfig pe; pe.attack = 0.005; pe.decay = 0.15; pe.sustain = 0.0; pe.release = 0.02;
        p2.env = pe;
        tb.custom = { {1.0, 1.0f}, p2 };
        Track t; t.notes = {{Note::A4, 1.0}}; t.timbre = tb;
        const auto x = renderMonoSamples(t, cfg);

        const auto early = sliceSec(x, 44100.0, 0.05, 0.20);
        const auto late  = sliceSec(x, 44100.0, 0.70, 0.95);
        const double e2 = magAt(early, 44100.0, 880.0);
        const double l2 = magAt(late, 44100.0, 880.0);
        check(e2 > 0.0, "partial env: 2nd harmonic present early");
        check(l2 < 0.25 * e2, "partial env: 2nd harmonic faded late");
    }

    // 音高颤音：产生 FM 边带
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        auto renderV = [&](double cents) {
            Timbre tb;
            tb.wave = Wave::Sine;
            tb.vibratoHz = 5.0;
            tb.vibratoCents = cents;
            tb.vibratoDelay = 0.0;
            Track t; t.notes = {{Note::A4, 1.0}}; t.timbre = tb;
            return renderMonoSamples(t, cfg);
        };

        const auto on  = renderV(60.0);
        const auto off = renderV(0.0);
        const auto onSeg  = sliceSec(on, 44100.0, 0.3, 0.9);
        const auto offSeg = sliceSec(off, 44100.0, 0.3, 0.9);

        const double fLo = 440.0 * std::pow(2.0, -60.0 / 1200.0);
        const double fHi = 440.0 * std::pow(2.0,  60.0 / 1200.0);
        const double sideOn  = magAt(onSeg, 44100.0, fLo) + magAt(onSeg, 44100.0, fHi);
        const double sideOff = magAt(offSeg, 44100.0, fLo) + magAt(offSeg, 44100.0, fHi);
        check(sideOn > 5.0 * sideOff, "vibrato creates FM sidebands");
    }

    // 双段逐分音衰减：快段让高次一开始就更快衰减，慢尾仍保留
    {
        SynthConfig cfg;
        cfg.sampleRate = 44100;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        auto renderTwo = [&](bool fast) {
            Timbre tb;
            tb.custom = { {1.0, 1.0f}, {2.0, 0.7f}, {4.0, 0.4f} };
            tb.spectralDecay     = 0.8;
            tb.spectralDecayTime = 2.0;
            if (fast) {
                tb.spectralDecayFast     = 2.5;
                tb.spectralDecayFastTime = 0.15;
                tb.spectralDecayFastMix  = 0.5;
            }
            Track t; t.notes = {{Note::A4, 1.0}}; t.timbre = tb;
            return renderMonoSamples(t, cfg);
        };

        const auto slow = renderTwo(false);
        const auto two  = renderTwo(true);
        auto m1760 = [](const std::vector<double>& x) { return magAt(x, 44100.0, 1760.0); };

        const double eS = m1760(sliceSec(slow, 44100.0, 0.02, 0.08));
        const double eT = m1760(sliceSec(two,  44100.0, 0.02, 0.08));
        const double mS = m1760(sliceSec(slow, 44100.0, 0.20, 0.30));
        const double mT = m1760(sliceSec(two,  44100.0, 0.20, 0.30));
        const double lS = m1760(sliceSec(slow, 44100.0, 0.70, 0.90));
        const double lT = m1760(sliceSec(two,  44100.0, 0.70, 0.90));

        check(eT < 0.7 * eS, "two-stage: fast component decays highs early");
        // 晚段的衰减率应与慢段一致（斜率相同）
        const double ratioT = lT / std::max(1e-12, mT);
        const double ratioS = lS / std::max(1e-12, mS);
        check(std::fabs(ratioT - ratioS) < 0.12, "two-stage: late decay follows slow rate");
    }

    if (g_failures == 0) {
        std::printf("synth_voice_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
