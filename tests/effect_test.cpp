#include "synth/Effect.hpp"
#include "synth/NoteSynth.hpp"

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

static std::vector<double> renderMono(const Song& song, const SynthConfig& cfg) {
    AudioDataBuffer buf(SampleType::S16, 1, cfg.sampleRate);
    renderSong(song, buf, cfg);
    std::vector<double> out;
    const std::size_t ss = buf.bytesPerSample();
    for (std::size_t off = 0; off + ss <= buf.byteSize(); off += ss) {
        out.push_back(sample_codec::decode(buf.sampleType(), buf.data() + off));
    }
    return out;
}

static double sumLRDiff(const AudioDataBuffer& b) {
    const std::size_t ss = b.bytesPerSample();
    double d = 0.0;
    for (std::size_t f = 0; f < b.frames(); ++f) {
        const std::size_t base = f * b.channels() * ss;
        const double l = sample_codec::decode(b.sampleType(), b.data() + base);
        double r = 0.0;
        if (b.channels() > 1) r = sample_codec::decode(b.sampleType(), b.data() + base + ss);
        d += std::fabs(l - r);
    }
    return d;
}

static double energyWindow(const std::vector<double>& x, double sr, double t0, double t1) {
    const std::size_t a = static_cast<std::size_t>(t0 * sr);
    const std::size_t b = std::min(x.size(), static_cast<std::size_t>(t1 * sr));
    double e = 0.0; std::size_t n = 0;
    for (std::size_t i = a; i < b; ++i) { e += x[i] * x[i]; ++n; }
    return n ? std::sqrt(e / static_cast<double>(n)) : 0.0;
}

int main() {
    // 延迟：短音后 time 秒出现回声，且尾音延长输出
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        Effect d;
        d.kind = EffectKind::Delay;
        d.delay.time = 0.2;
        d.delay.feedback = 0.3;
        d.delay.mix = 1.0;
        d.delay.lowpass = 20000.0;
        d.delay.highpass = 20.0;
        cfg.bus = { d };

        Track t;
        t.notes = {{Note::A4, 0.03}};
        t.sends = {1.0f};
        Song s; s.tracks = {t};

        const auto x = renderMono(s, cfg);
        const double direct = energyWindow(x, 8000.0, 0.0, 0.05);
        const double echo   = energyWindow(x, 8000.0, 0.19, 0.24);
        const double gap    = energyWindow(x, 8000.0, 0.10, 0.18);

        check(direct > 0.0, "delay: direct signal present");
        check(echo > 0.05 * direct, "delay: echo present at t=time");
        check(echo > gap, "delay: echo stands out from the gap");
        check(x.size() / 8000.0 > 0.15, "delay: output tail extended");
    }

    // 无总线效果时不产生尾音（长度与音符时长一致）
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;
        Track t; t.notes = {{Note::A4, 0.1}};
        Song s; s.tracks = {t};
        const auto x = renderMono(s, cfg);
        check(x.size() / 8000.0 < 0.3, "no bus: no artificial tail");
    }

    // 合唱：立体声去相关（L≠R）
    {
        SynthConfig cfg;
        cfg.sampleRate = 8000;
        cfg.amplitude = 0.5;
        cfg.dcBlock = false;
        cfg.toneHigh = 0.0;
        cfg.toneLow = 0.0;

        Effect c;
        c.kind = EffectKind::Chorus;
        c.chorus.rate = 1.0;
        c.chorus.depthMs = 3.0;
        c.chorus.mix = 1.0;
        c.chorus.voices = 3;
        cfg.bus = { c };

        Track t;
        t.notes = {{Note::A4, 0.5}};
        t.sends = {1.0f};
        t.pan = 0.5;
        t.width = 1.0;
        Song s; s.tracks = {t};

        AudioDataBuffer wet(SampleType::S16, 2, cfg.sampleRate);
        renderSong(s, wet, cfg);

        SynthConfig dry = cfg; dry.bus.clear();
        AudioDataBuffer dryBuf(SampleType::S16, 2, cfg.sampleRate);
        renderSong(s, dryBuf, dry);

        check(sumLRDiff(wet) > 0.5, "chorus decorrelates L/R");
        long diff = 0;
        for (std::size_t i = 0; i < wet.byteSize() && i < dryBuf.byteSize(); ++i) {
            diff += std::abs(static_cast<int>(wet.data()[i]) - static_cast<int>(dryBuf.data()[i]));
        }
        check(diff > 0, "chorus changes render");
    }

    if (g_failures == 0) {
        std::printf("effect_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
