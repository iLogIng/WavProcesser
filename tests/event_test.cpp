#include "synth/Event.hpp"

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

int main() {
    // 顺序旋律 -> 事件：起点相接、时长/音高正确
    const std::vector<ExNote> notes = {{Note::C4, 0.5}, {Note::D4, 0.25}, {Note::E4, 1.0}};
    const std::vector<NoteEvent> ev = synth_event::eventsFromNotes(notes, 0.0);
    check(ev.size() == 3, "event count");
    check(std::fabs(ev[0].start - 0.0) < 1e-12 && std::fabs(ev[0].duration - 0.5) < 1e-12, "event0");
    check(std::fabs(ev[1].start - 0.5) < 1e-12 && std::fabs(ev[1].duration - 0.25) < 1e-12, "event1");
    check(std::fabs(ev[2].start - 0.75) < 1e-12 && std::fabs(ev[2].duration - 1.0) < 1e-12, "event2");
    check(ev[0].note == Note::C4 && ev[2].note == Note::E4, "event notes");

    // 起始偏移
    const std::vector<NoteEvent> ev2 = synth_event::eventsFromNotes(notes, 2.0);
    check(std::fabs(ev2[0].start - 2.0) < 1e-12, "start offset");

    // 稳定排序
    std::vector<NoteEvent> unsorted;
    unsorted.push_back({Note::A4, 1.0, 0.5, 1.0f});
    unsorted.push_back({Note::B4, 0.0, 0.5, 1.0f});
    unsorted.push_back({Note::C5, 0.5, 0.5, 1.0f});
    const std::vector<NoteEvent> s = synth_event::sortedByStart(unsorted);
    check(s[0].note == Note::B4 && s[1].note == Note::C5 && s[2].note == Note::A4, "sorted by start");

    // 逐事件覆盖字段可设
    NoteEvent e;
    e.timbre = Timbre{};
    e.envelope = AdsrConfig{};
    e.pan = 0.25;
    check(e.timbre.has_value() && e.envelope.has_value() && e.pan.has_value(), "overrides settable");

    if (g_failures == 0) {
        std::printf("event_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
