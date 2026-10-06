#pragma once
#include "synth/Melody.hpp"
#include "synth/Note.hpp"

#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

// 《静水》(Still Water)
// 一个长时间专注之后的心境：表层平静，底下一直在流动。
//
// 结构（约 2'34"）：
//   I.  潜流     —— 稀疏、试探，像在水下辨认方向
//   II. 微光     —— 主题第一次完整浮现（A 小调）
//   III.顺流     —— 转明亮（C 大调），节奏流动起来
//   IV. 汇涌     —— 高潮，加厚声部、升到高音区
//   V.  回流     —— 主题缩短回归，平静下来
//   VI. 余波     —— 收束为一个未完全落定的和弦
//
// 声部：主旋律 + 低音 + 三度/五度铺底 + 高潮八度加厚。
namespace still_water {

enum class Chord { Am, F, C, G, E };

struct Slot {
    Chord  chord   = Chord::Am;
    double seconds = 2.0;
};

struct Tones {
    Note root  = Note::A2;
    Note third = Note::C4;
    Note fifth = Note::E4;
};

inline Note transpose(Note n, int semitones) {
    if (n == Note::Rest) return Note::Rest;
    const int v = static_cast<int>(n) + semitones;
    if (v < static_cast<int>(kMinNote) || v > static_cast<int>(kMaxNote)) return Note::Rest;
    return static_cast<Note>(v);
}

inline Tones tones(Chord c) {
    switch (c) {
        case Chord::Am: return {Note::A2, Note::C4,  Note::E4};
        case Chord::F:  return {Note::F2, Note::A3,  Note::C4};
        case Chord::C:  return {Note::C3, Note::E4,  Note::G4};
        case Chord::G:  return {Note::G2, Note::B3,  Note::D4};
        case Chord::E:  return {Note::E2, Note::G3s, Note::B3};
    }
    return {Note::A2, Note::C4, Note::E4};
}

inline std::vector<Slot> progression() {
    const auto q = [](Chord c) { return Slot{c, 2.0}; };
    return {
        // I. 潜流
        q(Chord::Am), q(Chord::Am), q(Chord::F), q(Chord::F),
        q(Chord::C),  q(Chord::C),  q(Chord::E), q(Chord::E),
        // II. 微光
        q(Chord::Am), q(Chord::F), q(Chord::C), q(Chord::G),
        q(Chord::Am), q(Chord::F), q(Chord::G), q(Chord::Am),
        q(Chord::Am), q(Chord::F), q(Chord::C), q(Chord::G),
        q(Chord::Am), q(Chord::F), q(Chord::E), q(Chord::Am),
        // III. 顺流
        q(Chord::C),  q(Chord::G), q(Chord::Am), q(Chord::F),
        q(Chord::C),  q(Chord::G), q(Chord::F),  q(Chord::G),
        q(Chord::C),  q(Chord::G), q(Chord::Am), q(Chord::F),
        q(Chord::C),  q(Chord::G), q(Chord::F),  q(Chord::E),
        // IV. 汇涌
        q(Chord::Am), q(Chord::F), q(Chord::C), q(Chord::G),
        q(Chord::Am), q(Chord::F), q(Chord::G), q(Chord::Am),
        q(Chord::F),  q(Chord::C), q(Chord::G), q(Chord::Am),
        q(Chord::F),  q(Chord::G), q(Chord::E), q(Chord::Am),
        // V. 回流
        q(Chord::Am), q(Chord::F), q(Chord::C), q(Chord::G),
        q(Chord::Am), q(Chord::F), q(Chord::E), q(Chord::Am),
        q(Chord::F),  q(Chord::G), q(Chord::Am), q(Chord::Am),
        // VI. 余波
        q(Chord::Am), q(Chord::F), q(Chord::G), q(Chord::Am),
        q(Chord::Am), q(Chord::F), q(Chord::E), Slot{Chord::Am, 4.0},
    };
}

inline const std::vector<ExNote>& leadLine() {
    static const std::vector<ExNote> line = {
        // I. 潜流
        {Note::A4, 1.00}, {Note::Rest, 1.00},
        {Note::C5, 0.50}, {Note::B4, 0.50}, {Note::A4, 1.00},
        {Note::A4, 0.50}, {Note::G4, 0.50}, {Note::F4, 1.00},
        {Note::Rest, 2.00},
        {Note::G4, 1.00}, {Note::E4, 1.00},
        {Note::Rest, 2.00},
        {Note::B4, 1.00}, {Note::G4s, 1.00},
        {Note::Rest, 2.00},

        // II. 微光
        {Note::E4, 0.50}, {Note::A4, 0.50}, {Note::G4, 0.50}, {Note::E4, 0.50},
        {Note::F4, 0.50}, {Note::A4, 0.50}, {Note::C5, 1.00},
        {Note::B4, 0.50}, {Note::C5, 0.50}, {Note::G4, 1.00},
        {Note::F4, 0.50}, {Note::G4, 0.50}, {Note::D4, 1.00},
        {Note::A4, 0.50}, {Note::B4, 0.25}, {Note::C5, 0.25}, {Note::B4, 0.50}, {Note::A4, 0.50},
        {Note::A4, 0.50}, {Note::G4, 0.50}, {Note::F4, 1.00},
        {Note::G4, 0.50}, {Note::F4, 0.50}, {Note::E4, 0.50}, {Note::D4, 0.50},
        {Note::E4, 0.50}, {Note::C5, 0.50}, {Note::A4, 1.00},
        {Note::C5, 0.50}, {Note::E5, 0.50}, {Note::D5, 0.50}, {Note::C5, 0.50},
        {Note::C5, 0.50}, {Note::A4, 0.50}, {Note::F4, 1.00},
        {Note::B4, 0.50}, {Note::D5, 0.50}, {Note::G4, 1.00},
        {Note::F4, 0.50}, {Note::G4, 0.50}, {Note::B4, 1.00},
        {Note::A4, 0.50}, {Note::B4, 0.25}, {Note::C5, 0.25}, {Note::E5, 0.50}, {Note::D5, 0.50},
        {Note::C5, 0.50}, {Note::A4, 0.50}, {Note::F4, 1.00},
        {Note::G4s, 0.50}, {Note::B4, 0.50}, {Note::E5, 1.00},
        {Note::A4, 2.00},

        // III. 顺流
        {Note::E5, 0.50}, {Note::D5, 0.50}, {Note::C5, 0.50}, {Note::G4, 0.50},
        {Note::B4, 0.50}, {Note::D5, 0.50}, {Note::G4, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::E5, 1.00},
        {Note::F4, 0.50}, {Note::A4, 0.50}, {Note::C5, 1.00},
        {Note::G4, 0.50}, {Note::C5, 0.50}, {Note::E5, 0.50}, {Note::D5, 0.50},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G4, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::F5, 1.00},
        {Note::B4, 0.50}, {Note::D5, 0.50}, {Note::G5, 1.00},
        {Note::E5, 0.50}, {Note::G5, 0.50}, {Note::E5, 0.50}, {Note::C5, 0.50},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G4, 1.00},
        {Note::C5, 0.50}, {Note::E5, 0.50}, {Note::A5, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::F5, 1.00},
        {Note::G4, 0.50}, {Note::E5, 0.50}, {Note::C5, 1.00},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G4, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::F5, 1.00},
        {Note::B4, 0.50}, {Note::G5, 0.50}, {Note::E5, 1.00},

        // IV. 汇涌
        {Note::A5, 0.50}, {Note::E5, 0.50}, {Note::C5, 0.50}, {Note::A4, 0.50},
        {Note::F5, 0.50}, {Note::C5, 0.50}, {Note::A4, 1.00},
        {Note::E5, 0.50}, {Note::G5, 0.50}, {Note::E5, 0.50}, {Note::C5, 0.50},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G4, 0.50}, {Note::D5, 0.50},
        {Note::C5, 0.50}, {Note::E5, 0.50}, {Note::A5, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::F5, 1.00},
        {Note::B4, 0.50}, {Note::D5, 0.50}, {Note::G5, 1.00},
        {Note::A4, 0.50}, {Note::B4, 0.50}, {Note::C5, 0.50}, {Note::E5, 0.50},
        {Note::F5, 0.50}, {Note::E5, 0.50}, {Note::C5, 1.00},
        {Note::E5, 0.50}, {Note::G5, 0.50}, {Note::C6, 1.00},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G5, 1.00},
        {Note::C5, 0.50}, {Note::A4, 0.50}, {Note::E5, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::F5, 1.00},
        {Note::B4, 0.50}, {Note::D5, 0.50}, {Note::G5, 1.00},
        {Note::G4s, 0.50}, {Note::B4, 0.50}, {Note::E5, 1.00},
        {Note::A5, 2.00},

        // V. 回流
        {Note::E4, 0.50}, {Note::A4, 0.50}, {Note::G4, 0.50}, {Note::E4, 0.50},
        {Note::F4, 0.50}, {Note::A4, 0.50}, {Note::C5, 1.00},
        {Note::B4, 0.50}, {Note::C5, 0.50}, {Note::G4, 1.00},
        {Note::F4, 0.50}, {Note::G4, 0.50}, {Note::D4, 1.00},
        {Note::A4, 0.50}, {Note::B4, 0.25}, {Note::C5, 0.25}, {Note::B4, 0.50}, {Note::A4, 0.50},
        {Note::A4, 0.50}, {Note::G4, 0.50}, {Note::F4, 1.00},
        {Note::G4s, 0.50}, {Note::B4, 0.50}, {Note::E5, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::A4, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::F4, 1.00},
        {Note::G4, 0.50}, {Note::B4, 0.50}, {Note::D5, 1.00},
        {Note::C5, 0.50}, {Note::B4, 0.50}, {Note::A4, 1.00},
        {Note::A4, 2.00},

        // VI. 余波
        {Note::A4, 2.00},
        {Note::C5, 1.00}, {Note::A4, 1.00},
        {Note::B4, 1.00}, {Note::D5, 1.00},
        {Note::C5, 0.50}, {Note::B4, 0.50}, {Note::A4, 1.00},
        {Note::E4, 1.00}, {Note::C5, 1.00},
        {Note::A4, 1.50}, {Note::F4, 0.50},
        {Note::G4s, 1.00}, {Note::B4, 1.00},
        {Note::A4, 1.00}, {Note::C5, 1.00}, {Note::E5, 1.00}, {Note::B4, 1.00},
    };
    return line;
}

inline std::vector<ExNote> bassLine() {
    std::vector<ExNote> out;
    for (const auto& s : progression()) out.push_back({tones(s.chord).root, s.seconds});
    return out;
}

// which: 0 -> 三度，1 -> 五度；仅 [fromSlot, toSlot) 内发声
inline std::vector<ExNote> padLine(int which, int fromSlot, int toSlot) {
    std::vector<ExNote> out;
    const auto prog = progression();
    for (int i = 0; i < static_cast<int>(prog.size()); ++i) {
        const Tones t = tones(prog[i].chord);
        if (i < fromSlot || i >= toSlot) {
            out.push_back({Note::Rest, prog[i].seconds});
        } else {
            out.push_back({which == 0 ? t.third : t.fifth, prog[i].seconds});
        }
    }
    return out;
}

// 高潮段八度加厚：根音升高八度
inline std::vector<ExNote> octaveLine(int fromSlot, int toSlot) {
    std::vector<ExNote> out;
    const auto prog = progression();
    for (int i = 0; i < static_cast<int>(prog.size()); ++i) {
        if (i < fromSlot || i >= toSlot) {
            out.push_back({Note::Rest, prog[i].seconds});
        } else {
            out.push_back({transpose(tones(prog[i].chord).root, 12), prog[i].seconds});
        }
    }
    return out;
}

inline void route(Track& track, std::initializer_list<uint16_t> ch, std::initializer_list<float> g) {
    track.channels.assign(ch.begin(), ch.end());
    track.gains.assign(g.begin(), g.end());
}

inline Song makeStillWater() {
    const std::vector<Slot> prog = progression();
    const int total = static_cast<int>(prog.size());

    Track lead;
    lead.notes = leadLine();
    route(lead, {0, 1}, {1.0f, 1.0f});

    Track bass;
    bass.notes = bassLine();
    route(bass, {0, 1}, {0.75f, 0.75f});

    // 铺底：三度 + 五度合并为**一条事件化复音轨**（II 起到 V 结束），
    // 逐事件声像分开——演示"单声部复音 + 逐事件 pan/gain"。
    Track pad;
    {
        std::vector<NoteEvent> e3 = synth_event::eventsFromNotes(padLine(0, 8, total - 8));
        std::vector<NoteEvent> e5 = synth_event::eventsFromNotes(padLine(1, 8, total - 8));
        for (auto& e : e3) { e.pan = 0.30; e.gain *= 0.40f; }
        for (auto& e : e5) { e.pan = 0.70; e.gain *= 0.40f; }
        pad.events.reserve(e3.size() + e5.size());
        pad.events.insert(pad.events.end(), e3.begin(), e3.end());
        pad.events.insert(pad.events.end(), e5.begin(), e5.end());
        pad.width = 0.8;
    }

    // 高潮（IV，索引 40..56）八度加厚
    Track octave;
    octave.notes = octaveLine(40, 56);
    route(octave, {0, 1}, {0.35f, 0.35f});

    Song song;
    song.tracks = {lead, bass, pad, octave};
    return song;
}

} // namespace still_water

inline const Song kStillWaterSong = still_water::makeStillWater();
