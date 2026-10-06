#pragma once
#include "synth/Melody.hpp"
#include "synth/Note.hpp"

#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

// 《潮汐往返》(Ebb and Flow)
// 长音与短音彼此交织，像潮水：退时拖长，涨时碎密。
//
// 与《静水》《借来的时间》不同，这里：
//   * 长短音符交替，不用单一节奏型贯穿全曲；
//   * 每一段换一种调式，借用不同的音阶色彩表达不同情绪；
//   * 五个声部各有音区、节奏与声像区分；
//   * 低音不低于 D2、高音不高于 A5（钢琴音域内的中段）；
//   * 力度随段落起伏，是层次的一部分。约 2'28"。
//
// 结构 / 调式：
//   I.  退潮    D 爱奥利亚（自然小调）—— 回望
//   II. 潜流    D 多利亚（升六度）—— 一线希望
//   III.浮光    D 伊奥尼亚（大调）—— 明亮、流动
//   IV. 暗涌    D 混合利底亚 + 属和弦（含 C#）—— 张力
//   V.  回流    回到爱奥利亚，末句皮卡迪三度收束
//   VI. 余波    D 大调长音消散
namespace ebb_and_flow {

inline constexpr double kBar = 2.0;   // 4 拍 × 0.5s

enum class Chord { Dm, Gm, Bb, C, A, Am, D, G, Bm, Em };

enum class Deg { Root, Third, Fifth, Root12 };

struct Tones {
    Note root  = Note::D2;
    Note third = Note::F4;
    Note fifth = Note::A4;
};

inline Note transpose(Note n, int semitones) {
    if (n == Note::Rest) return Note::Rest;
    const int v = static_cast<int>(n) + semitones;
    if (v < static_cast<int>(kMinNote) || v > static_cast<int>(kMaxNote)) return Note::Rest;
    return static_cast<Note>(v);
}

inline Tones tones(Chord c) {
    switch (c) {
        case Chord::Dm: return {Note::D2,  Note::F4,  Note::A4};
        case Chord::Gm: return {Note::G2,  Note::A3s, Note::D4};
        case Chord::Bb: return {Note::A2s, Note::D4,  Note::F4};
        case Chord::C:  return {Note::C3,  Note::E4,  Note::G4};
        case Chord::A:  return {Note::A2,  Note::C4s, Note::E4};
        case Chord::Am: return {Note::A2,  Note::C4,  Note::E4};
        case Chord::D:  return {Note::D2,  Note::F4s, Note::A4};
        case Chord::G:  return {Note::G2,  Note::B3,  Note::D4};
        case Chord::Bm: return {Note::B2,  Note::D4,  Note::F4s};
        case Chord::Em: return {Note::E2,  Note::G3,  Note::B3};
    }
    return {Note::D2, Note::F4, Note::A4};
}

inline Note tone(Chord c, Deg d) {
    const Tones t = tones(c);
    switch (d) {
        case Deg::Root:   return t.root;
        case Deg::Third:  return t.third;
        case Deg::Fifth:  return t.fifth;
        case Deg::Root12: return transpose(t.root, 12);
    }
    return t.root;
}

struct Hit {
    double offset;
    Deg    degree;
    double dur;
};

inline void emitBar(std::vector<ExNote>& out, Chord chord, const std::vector<Hit>& pattern, float gain) {
    double cursor = 0.0;
    for (const auto& h : pattern) {
        if (h.offset > cursor) out.push_back({Note::Rest, h.offset - cursor, gain});
        ExNote n = {tone(chord, h.degree), h.dur};
        n.gain = gain;
        out.push_back(n);
        cursor = h.offset + h.dur;
    }
    if (kBar > cursor) out.push_back({Note::Rest, kBar - cursor, gain});
}

inline ExNote rest(double seconds) { return ExNote{Note::Rest, seconds, 1.0f}; }

inline std::vector<ExNote> transposed(const std::vector<ExNote>& seq, int semitones) {
    std::vector<ExNote> out;
    out.reserve(seq.size());
    for (const auto& n : seq) {
        ExNote e = n;
        e.note = transpose(n.note, semitones);
        out.push_back(e);
    }
    return out;
}

inline std::vector<ExNote> scaled(std::vector<ExNote> seq, float f) {
    for (auto& n : seq) n.gain *= f;
    return seq;
}

inline void append(std::vector<ExNote>& dst, const std::vector<ExNote>& src) {
    dst.insert(dst.end(), src.begin(), src.end());
}

// ── 力度（层次的一部分） ───────────────────────────────
inline float sectionGain(int bar) {
    if (bar < 8)  return 0.70f;   // I  退潮
    if (bar < 24) return 0.85f;   // II 潜流
    if (bar < 40) return 1.00f;   // III 浮光
    if (bar < 56) return 1.15f;   // IV 暗涌
    if (bar < 68) return 0.90f;   // V  回流
    return 0.60f;                 // VI 余波
}

// ── 低音：慢段长、动段碎 ───────────────────────────────
inline const std::vector<Hit>& bassCalm() {
    static const std::vector<Hit> p = {
        {0.0, Deg::Root, 1.0}, {1.0, Deg::Fifth, 1.0},
    };
    return p;
}
inline const std::vector<Hit>& bassFlow() {
    static const std::vector<Hit> p = {
        {0.0, Deg::Root, 0.75}, {0.75, Deg::Root, 0.25}, {1.0, Deg::Fifth, 0.5}, {1.5, Deg::Root, 0.5},
    };
    return p;
}
inline const std::vector<Hit>& bassDrive() {
    static const std::vector<Hit> p = {
        {0.0, Deg::Root, 0.5}, {0.5, Deg::Root, 0.25}, {0.75, Deg::Fifth, 0.5},
        {1.25, Deg::Root, 0.25}, {1.5, Deg::Fifth, 0.5},
    };
    return p;
}
inline const std::vector<Hit>& bassLong() {
    static const std::vector<Hit> p = {{0.0, Deg::Root, 2.0}};
    return p;
}

inline const std::vector<Hit>& padThird() {
    static const std::vector<Hit> p = {{0.0, Deg::Third, 2.0}};
    return p;
}
inline const std::vector<Hit>& padFifth() {
    static const std::vector<Hit> p = {{0.0, Deg::Fifth, 2.0}};
    return p;
}
// 内声部流动：八分音型，只在明亮/张力段出现
inline const std::vector<Hit>& motionPattern() {
    static const std::vector<Hit> p = {
        {0.00, Deg::Root12, 0.25}, {0.25, Deg::Fifth, 0.25},
        {0.50, Deg::Third,  0.25}, {0.75, Deg::Fifth, 0.25},
        {1.00, Deg::Root12, 0.25}, {1.25, Deg::Fifth, 0.25},
        {1.50, Deg::Third,  0.25}, {1.75, Deg::Fifth, 0.25},
    };
    return p;
}

// ── 旋律（8/16/16/16/12/6 小节，每小节 2s） ────────────
inline const std::vector<ExNote>& leadI() {
    static const std::vector<ExNote> v = {
        {Note::A4, 1.00}, {Note::F4, 0.50}, {Note::E4, 0.50},
        {Note::D4, 1.00}, {Note::G4, 0.50}, {Note::A4, 0.50},
        {Note::F4, 1.50}, {Note::G4, 0.50},
        {Note::E4, 1.00}, {Note::D4, 1.00},
        {Note::A4, 0.75}, {Note::C5, 0.25}, {Note::A4, 0.50}, {Note::F4, 0.50},
        {Note::G4, 0.50}, {Note::A4, 0.50}, {Note::A4s, 1.00},
        {Note::A4, 1.00}, {Note::C5, 0.50}, {Note::E5, 0.50},
        {Note::D5, 1.00}, {Note::A4, 1.00},
    };
    return v;
}

inline const std::vector<ExNote>& leadII() {
    static const std::vector<ExNote> v = {
        {Note::D5, 0.50}, {Note::E5, 0.25}, {Note::F5, 0.25}, {Note::A5, 1.00},
        {Note::G5, 0.50}, {Note::F5, 0.50}, {Note::D5, 1.00},
        {Note::E5, 0.50}, {Note::D5, 0.50}, {Note::C5, 0.50}, {Note::B4, 0.50},
        {Note::A4, 1.00}, {Note::D5, 0.50}, {Note::E5, 0.50},
        {Note::F5, 0.75}, {Note::E5, 0.25}, {Note::D5, 0.50}, {Note::A4, 0.50},
        {Note::G4, 0.50}, {Note::B4, 0.50}, {Note::D5, 1.00},
        {Note::C5, 1.00}, {Note::E5, 0.50}, {Note::D5, 0.50},
        {Note::D5, 1.50}, {Note::A4, 0.50},
        {Note::A5, 0.50}, {Note::G5, 0.25}, {Note::F5, 0.25}, {Note::E5, 1.00},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G4, 1.00},
        {Note::E5, 0.75}, {Note::G5, 0.75}, {Note::E5, 0.50},
        {Note::F5, 0.50}, {Note::E5, 0.50}, {Note::D5, 1.00},
        {Note::A4, 0.25}, {Note::C5, 0.25}, {Note::D5, 0.50}, {Note::F5, 1.00},
        {Note::G5, 0.50}, {Note::F5, 0.50}, {Note::D5, 1.00},
        {Note::E5, 0.50}, {Note::C5, 0.50}, {Note::A4, 1.00},
        {Note::D5, 2.00},
    };
    return v;
}

inline const std::vector<ExNote>& leadIII() {
    static const std::vector<ExNote> v = {
        {Note::D5, 0.50}, {Note::E5, 0.25}, {Note::F5s, 0.25}, {Note::A5, 1.00},
        {Note::B4, 0.50}, {Note::D5, 0.50}, {Note::G5, 1.00},
        {Note::C5s, 0.50}, {Note::E5, 0.50}, {Note::A5, 1.00},
        {Note::B4, 1.00}, {Note::D5, 0.50}, {Note::F5s, 0.50},
        {Note::A5, 0.75}, {Note::G5, 0.25}, {Note::F5s, 0.50}, {Note::E5, 0.50},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G4, 1.00},
        {Note::E5, 1.00}, {Note::C5s, 0.50}, {Note::A4, 0.50},
        {Note::D5, 2.00},
        {Note::G5, 0.50}, {Note::F5s, 0.25}, {Note::E5, 0.25}, {Note::D5, 1.00},
        {Note::E5, 0.50}, {Note::G5, 0.50}, {Note::B4, 1.00},
        {Note::A4, 0.50}, {Note::C5s, 0.50}, {Note::E5, 0.50}, {Note::A5, 0.50},
        {Note::F5s, 0.50}, {Note::E5, 0.50}, {Note::D5, 1.00},
        {Note::B4, 0.25}, {Note::D5, 0.25}, {Note::G5, 0.50}, {Note::B4, 1.00},
        {Note::C5s, 0.50}, {Note::E5, 0.50}, {Note::A5, 1.00},
        {Note::A5, 0.50}, {Note::G5, 0.50}, {Note::F5s, 0.50}, {Note::E5, 0.50},
        {Note::D5, 2.00},
    };
    return v;
}

inline const std::vector<ExNote>& leadIV() {
    static const std::vector<ExNote> v = {
        {Note::D5, 0.50}, {Note::A5, 0.50}, {Note::F5s, 0.50}, {Note::D5, 0.50},
        {Note::E5, 0.50}, {Note::G5, 0.50}, {Note::C5, 1.00},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G4, 1.00},
        {Note::A4, 1.00}, {Note::D5, 0.50}, {Note::F5s, 0.50},
        {Note::D5, 0.25}, {Note::F5s, 0.25}, {Note::A5, 0.50}, {Note::G5, 0.50}, {Note::F5s, 0.50},
        {Note::C5, 0.50}, {Note::E5, 0.50}, {Note::G5, 1.00},
        {Note::C5s, 0.50}, {Note::E5, 0.50}, {Note::A5, 1.00},
        {Note::D5, 1.00}, {Note::A5, 1.00},
        {Note::A5, 0.50}, {Note::G5, 0.50}, {Note::F5s, 0.50}, {Note::E5, 0.50},
        {Note::E5, 1.00}, {Note::C5, 0.50}, {Note::A4, 0.50},
        {Note::D5, 0.50}, {Note::B4, 0.50}, {Note::G5, 1.00},
        {Note::F5s, 0.50}, {Note::E5, 0.50}, {Note::D5, 1.00},
        {Note::A4, 0.50}, {Note::C5, 0.50}, {Note::E5, 1.00},
        {Note::G4, 0.50}, {Note::C5, 0.50}, {Note::E5, 1.00},
        {Note::A4, 0.50}, {Note::C5s, 0.50}, {Note::E5, 0.50}, {Note::A5, 0.50},
        {Note::D5, 2.00},
    };
    return v;
}

inline const std::vector<ExNote>& leadV() {
    static const std::vector<ExNote> v = {
        {Note::D5, 1.00}, {Note::F4, 0.50}, {Note::E4, 0.50},
        {Note::G4, 0.50}, {Note::A4s, 0.50}, {Note::D5, 1.00},
        {Note::F4, 1.00}, {Note::D4, 1.00},
        {Note::E5, 0.50}, {Note::C5s, 0.50}, {Note::A4, 1.00},
        {Note::A4, 1.00}, {Note::D5, 1.00},
        {Note::G4, 0.50}, {Note::A4, 0.50}, {Note::A4s, 0.50}, {Note::D5, 0.50},
        {Note::A5, 0.50}, {Note::G5, 0.25}, {Note::E5, 0.25}, {Note::C5s, 1.00},
        {Note::D5, 1.00}, {Note::F5s, 0.50}, {Note::A5, 0.50},
        {Note::A4, 0.50}, {Note::D5, 0.50}, {Note::F5s, 0.50}, {Note::A5, 0.50},
        {Note::G5, 0.50}, {Note::F5, 0.50}, {Note::D5, 1.00},
        {Note::E5, 0.50}, {Note::C5s, 0.50}, {Note::A4, 1.00},
        {Note::D5, 2.00},
    };
    return v;
}

inline const std::vector<ExNote>& leadVI() {
    static const std::vector<ExNote> v = {
        {Note::D5, 1.50}, {Note::E5, 0.50},
        {Note::F5s, 1.00}, {Note::A5, 1.00},
        {Note::G5, 1.00}, {Note::D5, 1.00},
        {Note::A5, 2.00},
        {Note::E5, 1.00}, {Note::C5s, 1.00},
        {Note::D5, 2.00},
    };
    return v;
}

// ── 全曲和声（每小节一个和弦） ─────────────────────────
inline void pushChords(std::vector<Chord>& dst, const std::vector<Chord>& src) {
    dst.insert(dst.end(), src.begin(), src.end());
}

inline std::vector<Chord> fullProgression() {
    const std::vector<Chord> secI = {
        Chord::Dm, Chord::Gm, Chord::Bb, Chord::C, Chord::Dm, Chord::Gm, Chord::Am, Chord::Dm,
    };
    const std::vector<Chord> secII = {
        Chord::Dm, Chord::G, Chord::C, Chord::Dm, Chord::Dm, Chord::G, Chord::Am, Chord::Dm,
        Chord::Dm, Chord::G, Chord::C, Chord::Dm, Chord::Dm, Chord::G, Chord::Am, Chord::Dm,
    };
    const std::vector<Chord> secIII = {
        Chord::D, Chord::G, Chord::A, Chord::Bm, Chord::D, Chord::G, Chord::A, Chord::D,
        Chord::G, Chord::Em, Chord::A, Chord::D, Chord::G, Chord::A, Chord::D, Chord::D,
    };
    const std::vector<Chord> secIV = {
        Chord::D, Chord::C, Chord::G, Chord::D, Chord::D, Chord::C, Chord::A, Chord::D,
        Chord::D, Chord::C, Chord::G, Chord::D, Chord::Am, Chord::C, Chord::A, Chord::D,
    };
    const std::vector<Chord> secV = {
        Chord::Dm, Chord::Gm, Chord::Bb, Chord::A, Chord::Dm, Chord::Gm, Chord::A, Chord::D,
        Chord::D, Chord::Gm, Chord::A, Chord::D,
    };
    const std::vector<Chord> secVI = {
        Chord::D, Chord::D, Chord::G, Chord::D, Chord::A, Chord::D,
    };
    std::vector<Chord> p;
    pushChords(p, secI);
    pushChords(p, secII);
    pushChords(p, secIII);
    pushChords(p, secIV);
    pushChords(p, secV);
    pushChords(p, secVI);
    return p;
}

inline void route(Track& track, std::initializer_list<uint16_t> ch, std::initializer_list<float> g) {
    track.channels.assign(ch.begin(), ch.end());
    track.gains.assign(g.begin(), g.end());
}

inline Song makeEbbAndFlow() {
    const std::vector<Chord> prog = fullProgression();
    const int bars = static_cast<int>(prog.size());

    std::vector<ExNote> bass, padL, padR, motion;

    for (int i = 0; i < bars; ++i) {
        const Chord c = prog[i];
        const float g = sectionGain(i);

        const std::vector<Hit>* bp = &bassCalm();
        if (i < 8)        bp = &bassCalm();
        else if (i < 40)  bp = &bassFlow();
        else if (i < 56)  bp = &bassDrive();
        else if (i < 68)  bp = &bassCalm();
        else              bp = &bassLong();
        emitBar(bass, c, *bp, g * 0.9f);

        const float padGain = g * ((i >= 8) ? 0.5f : 0.35f);
        emitBar(padL, c, padThird(), padGain);
        emitBar(padR, c, padFifth(), padGain);

        if (i >= 24 && i < 56) emitBar(motion, c, motionPattern(), g * 0.5f);
        else                   motion.push_back(rest(kBar));
    }

    std::vector<ExNote> lead;
    append(lead, scaled(leadI(),   sectionGain(0)));
    append(lead, scaled(leadII(),  sectionGain(8)));
    append(lead, scaled(leadIII(), sectionGain(24)));
    append(lead, scaled(leadIV(),  sectionGain(40)));
    append(lead, scaled(leadV(),   sectionGain(56)));
    append(lead, scaled(leadVI(),  sectionGain(68)));

    Track leadT;   leadT.notes = lead;    route(leadT,   {0, 1}, {1.00f, 1.00f});
    Track bassT;   bassT.notes = bass;    route(bassT,   {0, 1}, {0.85f, 0.85f});
    Track padLT;   padLT.notes = padL;    route(padLT,   {0},    {0.45f});
    Track padRT;   padRT.notes = padR;    route(padRT,   {1},    {0.45f});
    Track motionT; motionT.notes = motion; route(motionT, {0, 1}, {0.50f, 0.50f});

    Song song;
    song.tracks = {leadT, bassT, padLT, padRT, motionT};
    return song;
}

} // namespace ebb_and_flow

inline const Song kEbbAndFlowSong = ebb_and_flow::makeEbbAndFlow();
