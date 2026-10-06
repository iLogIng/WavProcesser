#include "synth/Chord.hpp"
#include "synth/NoteSynth.hpp"
#include "wav/SampleCodec.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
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

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

int main() {
    constexpr uint32_t kRate = 8000;

    // 和弦展开：{{C4,E4,G4},{D4}} -> 一条事件化复音轨
    {
        const std::vector<Step> melody = {
            { {Note::C4, 0.5}, {Note::E4, 0.5}, {Note::G4, 0.5} },
            { Note::D4, 0.5 },
        };
        const Song song = songFromSteps(melody, 2, 1.0f);

        check(song.tracks.size() == 1, "single polyphonic voice");
        const Track& t = song.tracks[0];
        check(t.events.size() == 4, "event count");

        check(t.events[0].note == Note::C4 && near(t.events[0].start, 0.0) && near(t.events[0].duration, 0.5),
              "chord tone C4 at 0");
        check(t.events[1].note == Note::E4 && near(t.events[1].start, 0.0), "chord tone E4 at 0");
        check(t.events[2].note == Note::G4 && near(t.events[2].start, 0.0), "chord tone G4 at 0");
        check(t.events[3].note == Note::D4 && near(t.events[3].start, 0.5) && near(t.events[3].duration, 0.5),
              "second step D4 at 0.5");

        AudioDataBuffer buf(SampleType::S16, 2, kRate);
        SynthConfig cfg;
        cfg.sampleRate = kRate;
        cfg.clipMode = ClipMode::Hard;
        renderSteps(melody, buf, cfg);
        check(buf.frames() == static_cast<std::size_t>(1.0 * kRate), "chord timeline frames");
    }

    // 步内不同时长：四分 + 十六分 -> 十六分发声自身时长后补 Rest，不被拉长
    {
        const std::vector<Step> melody = {
            { {Note::C4, 0.5}, {Note::E4, 0.125} },
        };
        const Song song = songFromSteps(melody, 1, 1.0f);

        check(song.tracks.size() == 1, "single polyphonic voice");
        const Track& t = song.tracks[0];
        check(t.events.size() == 2, "two events in the mixed-duration step");
        check(t.events[0].note == Note::C4 && near(t.events[0].duration, 0.5), "long note duration");
        check(t.events[1].note == Note::E4 && near(t.events[1].duration, 0.125),
              "short note keeps own duration");
        check(near(t.events[0].start, t.events[1].start), "chord members share start");

        AudioDataBuffer buf(SampleType::S16, 1, kRate);
        SynthConfig cfg;
        cfg.sampleRate = kRate;
        cfg.clipMode = ClipMode::Hard;
        renderSteps(melody, buf, cfg);
        check(buf.frames() == static_cast<std::size_t>(0.5 * kRate), "mixed-duration timeline frames");
    }

    // 软限幅：两路同相高增益叠加约 2.0
    {
        const std::vector<Step> melody = {
            { {Note::A4, 0.2}, {Note::A4, 0.2} },
        };
        const Song song = songFromSteps(melody, 1, 1.0f);

        SynthConfig soft;
        soft.sampleRate = kRate;
        soft.amplitude = 1.0;
        soft.clipMode = ClipMode::SoftClip;

        SynthConfig hard = soft;
        hard.clipMode = ClipMode::Hard;

        AudioDataBuffer a(SampleType::S16, 1, kRate);
        AudioDataBuffer b(SampleType::S16, 1, kRate);
        renderSong(song, a, soft);
        renderSong(song, b, hard);

        double maxA = 0.0, maxB = 0.0;
        for (std::size_t f = 0; f < a.frames(); ++f) {
            maxA = std::max(maxA, std::fabs(sampleAt(a, f, 0)));
            maxB = std::max(maxB, std::fabs(sampleAt(b, f, 0)));
        }
        check(maxA < 1.0, "soft clip stays below full scale");
        check(maxA > 0.9, "soft clip still reaches high level");
        check(maxB > 0.999, "hard clip reaches full scale");
    }

    if (g_failures == 0) {
        std::printf("chord_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
