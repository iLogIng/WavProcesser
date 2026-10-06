#include "synth/NoteSynth.hpp"
#include "wav/SampleCodec.hpp"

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

    // A 兼容：一条轨道扇出到双声道、逐通道增益不同 -> 右声道应为左声道的 0.5 倍
    {
        Song song;
        song.channels = 2;
        Track t;
        t.notes    = {{Note::A4, 0.25}, {Note::A4, 0.25}};
        t.channels = {0, 1};
        t.gains    = {1.0f, 0.5f};
        song.tracks = {t};

        AudioDataBuffer buf(SampleType::S16, 2, cfg.sampleRate);
        renderSong(song, buf, cfg);

        check(buf.frames() == static_cast<std::size_t>(0.5 * cfg.sampleRate), "A frame count");

        double maxdiff = 0.0;
        for (std::size_t f = 0; f < buf.frames(); ++f) {
            const double l = sampleAt(buf, f, 0);
            const double r = sampleAt(buf, f, 1);
            maxdiff = std::max(maxdiff, std::fabs(r - 0.5 * l));
        }
        check(maxdiff < 0.01, "A per-channel gain ratio");
    }

    // B：两条轨道分别指向不同通道、不同音高 -> 两通道内容不同且都有信号
    {
        Song song;
        song.channels = 2;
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
        song.channels = 2;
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

    if (g_failures == 0) {
        std::printf("render_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
