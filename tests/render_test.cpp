#include "synth/NoteSynth.hpp"
#include "wav/SampleCodec.hpp"
#include "wav/WavModel.hpp"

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

static double sampleAt(const AudioDataBuffer& b, std::size_t frame, std::size_t ch) {
    const std::size_t off = (frame * b.channels() + ch) * b.bytesPerSample();
    return sample_codec::decode(b.sampleType(), b.data() + off);
}

int main() {
    SynthConfig cfg;
    cfg.sampleRate = 8000;
    cfg.amplitude  = 0.5;

    // 一条轨道扇出到双声道、逐通道增益不同 -> 右声道应为左声道的 0.5 倍
    {
        Song song;
        Track t;
        t.notes    = {{Note::A4, 0.25}, {Note::A4, 0.25}};
        t.channels = {0, 1};
        t.gains    = {1.0f, 0.5f};
        song.tracks = {t};

        SynthConfig linear = cfg;
        linear.clipMode = ClipMode::Hard;   // 验证线性增益关系

        AudioDataBuffer buf(SampleType::S16, 2, cfg.sampleRate);
        renderSong(song, buf, linear);

        check(buf.frames() == static_cast<std::size_t>(0.5 * cfg.sampleRate), "fan-out frame count");

        double maxdiff = 0.0;
        for (std::size_t f = 0; f < buf.frames(); ++f) {
            const double l = sampleAt(buf, f, 0);
            const double r = sampleAt(buf, f, 1);
            maxdiff = std::max(maxdiff, std::fabs(r - 0.5 * l));
        }
        check(maxdiff < 0.01, "A per-channel gain ratio");
    }

    // 两条轨道分别指向不同通道、不同音高 -> 两通道内容不同且都有信号
    {
        Song song;
        Track a; a.notes = {{Note::A4, 0.5}}; a.channels = {0}; a.gains = {1.0f};
        Track b; b.notes = {{Note::A3, 0.5}}; b.channels = {1}; b.gains = {1.0f};
        song.tracks = {a, b};

        AudioDataBuffer buf(SampleType::S16, 2, cfg.sampleRate);
        renderSong(song, buf, cfg);

        double diff = 0.0, e0 = 0.0, e1 = 0.0;
        for (std::size_t f = 0; f < buf.frames(); ++f) {
            const double l = sampleAt(buf, f, 0);
            const double r = sampleAt(buf, f, 1);
            diff += std::fabs(l - r);
            e0 += l * l;
            e1 += r * r;
        }
        check(e0 > 0.0 && e1 > 0.0, "B both channels have signal");
        check(diff > 1.0, "B channels differ (independent pitch)");
    }

    // Rest 静音
    {
        Song song;
        Track t; t.notes = {{Note::Rest, 0.1}}; t.channels = {0, 1};
        song.tracks = {t};

        AudioDataBuffer buf(SampleType::S16, 2, cfg.sampleRate);
        renderSong(song, buf, cfg);

        double e = 0.0;
        for (std::size_t f = 0; f < buf.frames(); ++f) {
            e += std::fabs(sampleAt(buf, f, 0)) + std::fabs(sampleAt(buf, f, 1));
        }
        check(e == 0.0, "Rest is silent");
    }

    // renderMelody：单轨铺满所有通道（dual-mono）
    {
        AudioDataBuffer buf(SampleType::S16, 2, cfg.sampleRate);
        const std::vector<ExNote> notes = {{Note::A4, 0.25}, {Note::Rest, 0.25}};
        renderMelody(notes, buf, cfg);

        check(buf.frames() == static_cast<std::size_t>(0.5 * cfg.sampleRate),
              "renderMelody frame count");

        bool mono = true;
        double energy = 0.0;
        for (std::size_t f = 0; f < buf.frames(); ++f) {
            const double l = sampleAt(buf, f, 0);
            const double r = sampleAt(buf, f, 1);
            if (l != r) mono = false;
            energy += std::fabs(l);
        }
        check(mono, "renderMelody dual-mono");
        check(energy > 0.0, "renderMelody has signal");
    }

    // 渲染到非 S16 目标格式
    {
        const SampleType targets[] = {SampleType::U8, SampleType::S24, SampleType::S32,
                                      SampleType::F32, SampleType::F64};
        for (SampleType t : targets) {
            Song song;
            Track tk; tk.notes = {{Note::A4, 0.1}}; tk.channels = {0};
            song.tracks = {tk};

            AudioDataBuffer buf(t, 1, cfg.sampleRate);
            renderSong(song, buf, cfg);

            check(buf.frames() == 800, "format render frame count");
            check(buf.byteSize() == 800 * sample_codec::sampleBytes(t), "format render byte size");
            check(buf.sampleType() == t, "format render type");
        }
    }

    // ADSR 边界
    {
        AdsrConfig e;
        check(envelopeAt(0.0, 0.0, e) == 0.0, "adsr zero duration");

        e.attack = 0.1; e.decay = 0.1; e.sustain = 0.5; e.release = 0.1;
        check(envelopeAt(0.0, 0.15, e) == 0.0, "adsr clamped start");
        check(envelopeAt(0.15, 0.15, e) == 0.0, "adsr clamped end");
        for (double tt = 0.0; tt < 0.15; tt += 0.005) {
            const double v = envelopeAt(tt, 0.15, e);
            check(v >= 0.0 && v <= 1.0, "adsr bounded");
        }

        AdsrConfig z; z.sustain = 0.0;
        check(envelopeAt(0.5, 1.0, z) == 0.0, "adsr sustain zero");

        AdsrConfig na; na.attack = 0.0;
        check(envelopeAt(0.0, 1.0, na) == 1.0, "adsr zero attack starts at 1");
    }

    // 空 Song / 零长音符
    {
        AudioDataBuffer buf(SampleType::S16, 2, cfg.sampleRate);
        Song empty;
        renderSong(empty, buf, cfg);
        check(buf.frames() == 0, "empty song zero frames");

        Song song;
        Track t; t.notes = {{Note::A4, 0.0}, {Note::A4, 0.1}}; t.channels = {0};
        song.tracks = {t};
        AudioDataBuffer b2(SampleType::S16, 2, cfg.sampleRate);
        renderSong(song, b2, cfg);
        check(b2.frames() == 800, "zero-length note skipped");
    }

    // WavFormat API
    {
        FmtInfoBlock good{1, 2, 8000, 0, 4, 16};
        WavFormat wf(good);
        check(wf.isPcm(), "isPcm true");
        check(wf.isValidFmt(), "isValidFmt true");

        // 入参未提供 blockAlign/bytesPerSec 时应由 channels/bits/sampleRate 推导
        FmtInfoBlock zero{1, 2, 8000, 0, 0, 16};
        WavFormat wf2(zero);
        check(wf2.fmt().blockAlign == 4, "derived blockAlign");
        check(wf2.fmt().bytesPerSec == 32000, "derived bytesPerSec");
        check(wf2.isValidFmt(), "derived fmt valid");

        // 直接篡改后 isValidFmt 应能识别不一致
        WavFormat wf3(good);
        wf3.fmt().blockAlign = 3;
        check(!wf3.isValidFmt(), "isValidFmt false on inconsistent fmt");
    }

    // release 随音符时长缩放：应改变渲染结果，且结尾均淡出到 0
    {
        SynthConfig def = cfg;
        SynthConfig prop = cfg;
        prop.releaseProportional = true;
        prop.releaseRatio = 0.2;

        const std::vector<ExNote> notes = {{Note::A4, 0.1}};
        AudioDataBuffer a(SampleType::S16, 1, cfg.sampleRate);
        AudioDataBuffer b(SampleType::S16, 1, cfg.sampleRate);
        renderMelody(notes, a, def);
        renderMelody(notes, b, prop);

        bool differs = false;
        for (std::size_t f = 0; f < a.frames() && !differs; ++f) {
            if (sampleAt(a, f, 0) != sampleAt(b, f, 0)) differs = true;
        }
        check(differs, "proportional release changes render");

        check(std::fabs(sampleAt(a, a.frames() - 1, 0)) < 0.05, "default fades to zero");
        check(std::fabs(sampleAt(b, b.frames() - 1, 0)) < 0.05, "proportional fades to zero");
    }

    if (g_failures == 0) {
        std::printf("render_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
