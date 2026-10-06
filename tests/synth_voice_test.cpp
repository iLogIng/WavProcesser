#include "synth/NoteSynth.hpp"
#include "synth/Timbre.hpp"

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

    if (g_failures == 0) {
        std::printf("synth_voice_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
