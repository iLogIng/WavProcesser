#include "synth/Event.hpp"
#include "synth/NoteSynth.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

static AudioDataBuffer render(const Song& song, uint16_t ch, uint32_t rate) {
    AudioDataBuffer buf(SampleType::S16, ch, rate);
    SynthConfig cfg;
    cfg.sampleRate = rate;
    cfg.amplitude = 0.5;
    renderSong(song, buf, cfg);
    return buf;
}

static long diffBytes(const AudioDataBuffer& a, const AudioDataBuffer& b) {
    if (a.byteSize() != b.byteSize()) return -1;
    long d = 0;
    for (std::size_t i = 0; i < a.byteSize(); ++i) {
        d += std::abs(static_cast<int>(a.data()[i]) - static_cast<int>(b.data()[i]));
    }
    return d;
}

int main() {
    // 顺序旋律 -> 事件：起点相接、时长/音高正确
    const std::vector<ExNote> notes = {{Note::C4, 0.5}, {Note::D4, 0.25}, {Note::E4, 1.0}};
    const std::vector<NoteEvent> ev = synth_event::eventsFromNotes(notes, 0.0);
    check(ev.size() == 3, "event count");
    check(std::fabs(ev[0].start - 0.0) < 1e-12 && std::fabs(ev[0].duration - 0.5) < 1e-12, "event0");
    check(std::fabs(ev[1].start - 0.5) < 1e-12 && std::fabs(ev[1].duration - 0.25) < 1e-12, "event1");
    check(std::fabs(ev[2].start - 0.75) < 1e-12 && std::fabs(ev[2].duration - 1.0) < 1e-12, "event2");
    check(ev[0].note == Note::C4 && ev[2].note == Note::E4, "event notes");

    const std::vector<NoteEvent> ev2 = synth_event::eventsFromNotes(notes, 2.0);
    check(std::fabs(ev2[0].start - 2.0) < 1e-12, "start offset");

    std::vector<NoteEvent> unsorted;
    unsorted.push_back({Note::A4, 1.0, 0.5, 1.0f});
    unsorted.push_back({Note::B4, 0.0, 0.5, 1.0f});
    unsorted.push_back({Note::C5, 0.5, 0.5, 1.0f});
    const std::vector<NoteEvent> s = synth_event::sortedByStart(unsorted);
    check(s[0].note == Note::B4 && s[1].note == Note::C5 && s[2].note == Note::A4, "sorted by start");

    NoteEvent e;
    e.timbre = Timbre{};
    e.envelope = AdsrConfig{};
    e.pan = 0.25;
    check(e.timbre.has_value() && e.envelope.has_value() && e.pan.has_value(), "overrides settable");

    // 等价：一条含 3 个同时事件的复音轨 == 三条单音轨
    {
        Song evSong;
        Track vt;
        vt.events = {
            {Note::C4, 0.0, 0.4, 1.0f},
            {Note::E4, 0.0, 0.4, 1.0f},
            {Note::G4, 0.0, 0.4, 1.0f},
        };
        evSong.tracks = {vt};

        Song trSong;
        for (Note n : {Note::C4, Note::E4, Note::G4}) {
            Track u;
            u.notes = {{n, 0.4}};
            trSong.tracks.push_back(u);
        }
        check(diffBytes(render(evSong, 1, 8000), render(trSong, 1, 8000)) == 0,
              "polyphonic one-track equals three monophonic tracks");
    }

    // events 非空时忽略 notes
    {
        Song a;
        Track t;
        t.notes  = {{Note::Rest, 1.0}};
        t.events = {{Note::A4, 0.0, 0.5, 1.0f}};
        a.tracks = {t};

        Song b;
        Track u; u.events = {{Note::A4, 0.0, 0.5, 1.0f}};
        b.tracks = {u};

        check(diffBytes(render(a, 1, 8000), render(b, 1, 8000)) == 0, "events take precedence over notes");
    }

    // 逐事件声像：左右各一个事件
    {
        Song a;
        Track t;
        NoteEvent l{Note::A4, 0.0, 0.4, 1.0f}; l.pan = 0.0;
        NoteEvent r{Note::E5, 0.0, 0.4, 1.0f}; r.pan = 1.0;
        t.events = {l, r};
        a.tracks = {t};

        AudioDataBuffer buf = render(a, 2, 8000);
        const std::size_t ss = buf.bytesPerSample();
        double lr = 0.0;
        for (std::size_t f = 0; f < buf.frames(); ++f) {
            const std::size_t base = f * buf.channels() * ss;
            const double lv = sample_codec::decode(buf.sampleType(), buf.data() + base);
            const double rv = sample_codec::decode(buf.sampleType(), buf.data() + base + ss);
            lr += std::fabs(lv - rv);
        }
        check(lr > 1.0, "per-event pan decorrelates L/R");
    }

    // 逐事件音色 / 包络
    {
        Song def;
        Track t1; t1.events = {{Note::A4, 0.0, 0.4, 1.0f}};
        def.tracks = {t1};

        Song saw;
        Track t2;
        NoteEvent e2{Note::A4, 0.0, 0.4, 1.0f};
        Timbre sw; sw.wave = Wave::Saw; sw.partials = 10;
        e2.timbre = sw;
        t2.events = {e2};
        saw.tracks = {t2};
        check(diffBytes(render(def, 1, 8000), render(saw, 1, 8000)) > 0, "per-event timbre changes render");

        Song env;
        Track t3;
        NoteEvent e3{Note::A4, 0.0, 0.4, 1.0f};
        AdsrConfig ad; ad.attack = 0.2; ad.sustain = 0.2;
        e3.envelope = ad;
        t3.events = {e3};
        env.tracks = {t3};
        check(diffBytes(render(def, 1, 8000), render(env, 1, 8000)) > 0, "per-event envelope changes render");
    }

    if (g_failures == 0) {
        std::printf("event_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
