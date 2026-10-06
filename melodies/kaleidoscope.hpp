#pragma once
#include "synth/Melody.hpp"
#include "synth/Note.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <utility>
#include <vector>

// 《万花筒》(Kaleidoscope)
// 一个主题，被反复折射：同一份心事，从不同的角度照出来的颜色都不一样。
//
// 变奏曲式（F 大调为主，间以 d 小调与利底亚色彩），约 6'24"：
//   主题      — 朴素的自述
//   流动      — 心事开始流动
//   减值      — 急促，把主题切成一半时值
//   增值      — 拉长，像慢下来看清自己
//   倒影      — 主题上下翻转，陌生的熟悉
//   小调      — 转 d 小调，阴郁的一面
//   托卡塔    — 十六分音型疾走，主题在其上
//   卡农      — 主题被另一声部在下方模仿作答
//   圣咏      — 拉宽、庄重，像在陈述
//   明亮      — 利底亚色彩，豁然开朗
//   高潮      — 主题高八度再现，全部声部汇合
//   尾声      — 主题头慢慢回来，完全落定
//
// 底层是一段 8 小节的地（ground）反复：I–vi–ii–V–I–IV–V–I；
// 变奏的地随段落替换（平行小调、终止型等），但呼吸一致。
namespace kaleidoscope {

inline constexpr double kBar = 2.0;   // 4 拍 × 0.5s

enum class Chord { F, Dm, Gm, C, Bb, A };

struct Tones {
    Note root  = Note::F2;
    Note third = Note::A3;
    Note fifth = Note::C4;
};

inline Note transpose(Note n, int semitones) {
    if (n == Note::Rest) return Note::Rest;
    const int v = static_cast<int>(n) + semitones;
    if (v < static_cast<int>(kMinNote) || v > static_cast<int>(kMaxNote)) return Note::Rest;
    return static_cast<Note>(v);
}

inline Tones tones(Chord c) {
    switch (c) {
        case Chord::F:  return {Note::F2,  Note::A3,  Note::C4};
        case Chord::Dm: return {Note::D2,  Note::F3,  Note::A3};
        case Chord::Gm: return {Note::G2,  Note::A3s, Note::D4};
        case Chord::C:  return {Note::C3,  Note::E4,  Note::G4};
        case Chord::Bb: return {Note::A2s, Note::D4,  Note::F4};
        case Chord::A:  return {Note::A2,  Note::C4s, Note::E4};
    }
    return {Note::F2, Note::A3, Note::C4};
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

inline std::vector<ExNote> retimed(std::vector<ExNote> seq, double factor) {
    for (auto& n : seq) n.seconds *= factor;
    return seq;
}

// 旋律倒影：以第一个有音高的音为轴上下翻转
inline std::vector<ExNote> invert(const std::vector<ExNote>& seq) {
    int axis = -1;
    for (const auto& n : seq) if (n.note != Note::Rest) { axis = static_cast<int>(n.note); break; }
    std::vector<ExNote> out = seq;
    if (axis < 0) return out;
    for (auto& n : out) {
        if (n.note == Note::Rest) continue;
        int v = axis + (axis - static_cast<int>(n.note));
        v = std::clamp(v, static_cast<int>(kMinNote), static_cast<int>(kMaxNote));
        n.note = static_cast<Note>(v);
    }
    return out;
}

inline void append(std::vector<ExNote>& dst, const std::vector<ExNote>& src) {
    dst.insert(dst.end(), src.begin(), src.end());
}

// ── 主题与各变奏的旋律素材（各 8 小节 = 16s） ───────────

inline std::vector<ExNote> theme() {   // I–vi–ii–V–I–IV–V–I
    return {
        {Note::C5, 0.5}, {Note::D5, 0.5}, {Note::E5, 0.5}, {Note::F5, 0.5},
        {Note::A4, 1.0}, {Note::D5, 0.5}, {Note::F5, 0.5},
        {Note::G4, 1.0}, {Note::A4s, 0.5}, {Note::D5, 0.5},
        {Note::E5, 1.0}, {Note::C5, 1.0},
        {Note::F5, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::A4s, 1.0}, {Note::D5, 0.5}, {Note::F5, 0.5},
        {Note::E5, 1.0}, {Note::G5, 1.0},
        {Note::F5, 2.0},
    };
}

inline std::vector<ExNote> flowing() {
    return {
        {Note::C5, 0.5}, {Note::E5, 0.5}, {Note::F5, 0.5}, {Note::A5, 0.5},
        {Note::D5, 0.5}, {Note::F5, 0.5}, {Note::A5, 0.5}, {Note::F5, 0.5},
        {Note::A4s, 0.5}, {Note::D5, 0.5}, {Note::G5, 0.5}, {Note::D5, 0.5},
        {Note::C5, 0.5}, {Note::E5, 0.5}, {Note::G5, 1.0},
        {Note::A5, 0.5}, {Note::G5, 0.5}, {Note::F5, 0.5}, {Note::E5, 0.5},
        {Note::D5, 0.5}, {Note::F5, 0.5}, {Note::A5s, 1.0},
        {Note::C6, 0.5}, {Note::A5s, 0.5}, {Note::G5, 0.5}, {Note::E5, 0.5},
        {Note::F5, 2.0},
    };
}

inline std::vector<ExNote> minor() {   // i–VI–iv–V–i–VI–VII–V（d 小调）
    return {
        {Note::D5, 0.5}, {Note::E5, 0.5}, {Note::F5, 0.5}, {Note::E5, 0.5},
        {Note::D5, 1.0}, {Note::A4s, 0.5}, {Note::A4, 0.5},
        {Note::G4, 1.0}, {Note::A4s, 0.5}, {Note::D5, 0.5},
        {Note::C5s, 1.0}, {Note::E5, 1.0},
        {Note::F5, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::A4, 0.5},
        {Note::A4s, 1.0}, {Note::D5, 0.5}, {Note::F5, 0.5},
        {Note::E5, 1.0}, {Note::G5, 1.0},
        {Note::D5, 1.0}, {Note::C5s, 0.5}, {Note::A4, 0.5},
    };
}

inline std::vector<ExNote> bright() {   // 利底亚色彩（还原 4 级 B♪）
    return {
        {Note::F5, 0.5}, {Note::G5, 0.5}, {Note::A5, 0.5}, {Note::B5, 0.5},
        {Note::C6, 0.5}, {Note::B5, 0.5}, {Note::A5, 0.5}, {Note::G5, 0.5},
        {Note::F5, 1.0}, {Note::A5, 0.5}, {Note::C6, 0.5},
        {Note::A5s, 1.0}, {Note::A5, 0.5}, {Note::G5, 0.5},
        {Note::F5, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::A4s, 1.0}, {Note::D5, 0.5}, {Note::G5, 0.5},
        {Note::E5, 1.0}, {Note::G5, 1.0},
        {Note::F5, 2.0},
    };
}

inline std::vector<ExNote> codaLead() {
    return {
        {Note::A4, 2.0},
        {Note::F5, 2.0},
        {Note::D5, 2.0},
        {Note::C5, 2.0},
        {Note::A4, 1.0}, {Note::C5, 1.0},
        {Note::D5, 1.0}, {Note::F5, 1.0},
        {Note::E5, 2.0},
        {Note::F5, 2.0},
        {Note::C5, 0.5}, {Note::D5, 0.5}, {Note::E5, 0.5}, {Note::F5, 0.5},
        {Note::A4, 1.0}, {Note::D5, 1.0},
        {Note::A4s, 1.0}, {Note::D5, 1.0},
        {Note::E5, 1.0}, {Note::G5, 1.0},
        {Note::F5, 2.0},
        {Note::E5, 1.0}, {Note::C5, 1.0},
        {Note::A4, 0.5}, {Note::C5, 0.5}, {Note::F5, 1.0},
        {Note::F5, 2.0},
    };
}

// ── 和声地进行：每个变奏 16 小节（2 遍地） ───────────────
inline std::vector<Chord> ground(int variation) {
    switch (variation) {
        case 5:  return {Chord::Dm, Chord::Bb, Chord::Gm, Chord::A,
                         Chord::Dm, Chord::Bb, Chord::C,  Chord::A};
        case 6:  return {Chord::F,  Chord::C,  Chord::Dm, Chord::Bb,
                         Chord::F,  Chord::C,  Chord::Bb, Chord::C};
        case 8:  return {Chord::F,  Chord::Bb, Chord::Gm, Chord::C,
                         Chord::F,  Chord::Dm, Chord::Bb, Chord::C};
        case 9:  return {Chord::F,  Chord::C,  Chord::F,  Chord::Bb,
                         Chord::F,  Chord::Gm, Chord::C,  Chord::F};
        default: return {Chord::F,  Chord::Dm, Chord::Gm, Chord::C,
                         Chord::F,  Chord::Bb, Chord::C,  Chord::F};
    }
}

inline std::vector<Chord> fullProgression() {
    std::vector<Chord> p;
    for (int v = 0; v < 11; ++v) {
        const std::vector<Chord> g = ground(v);
        p.insert(p.end(), g.begin(), g.end());   // 2 遍地 = 16 小节
        p.insert(p.end(), g.begin(), g.end());
    }
    p.insert(p.end(), {
        Chord::F, Chord::Dm, Chord::Bb, Chord::C,
        Chord::F, Chord::Bb, Chord::C,  Chord::F,
        Chord::F, Chord::Dm, Chord::Bb, Chord::C,
        Chord::F, Chord::C,  Chord::F,  Chord::F,
    });
    return p;
}

// 低音：偶数变奏整小节长音，奇数变奏根音+五度分解
inline std::vector<ExNote> bassLine(const std::vector<Chord>& prog) {
    std::vector<ExNote> out;
    for (std::size_t i = 0; i < prog.size(); ++i) {
        const Tones t = tones(prog[i]);
        const int variation = static_cast<int>(i) / 16;
        if (variation < 11 && (variation % 2 == 1)) {
            out.push_back({t.root, 1.0});
            out.push_back({t.fifth, 1.0});
        } else {
            out.push_back({t.root, kBar});
        }
    }
    return out;
}

// 内声部：取距前一音最近的三度或五度（最近进行）
inline std::vector<ExNote> harmonyLine(const std::vector<Chord>& prog) {
    std::vector<ExNote> out;
    int prev = static_cast<int>(Note::A4s);
    for (Chord c : prog) {
        const Tones t = tones(c);
        const int cand[2] = {static_cast<int>(t.third), static_cast<int>(t.fifth)};
        const int chosen = std::abs(cand[0] - prev) <= std::abs(cand[1] - prev) ? cand[0] : cand[1];
        out.push_back({static_cast<Note>(chosen), kBar});
        prev = chosen;
    }
    return out;
}

// 托卡塔段（变奏 6）的十六分/八分音型
inline std::vector<ExNote> arpeggios(const std::vector<Chord>& prog, int fromBar, int toBar) {
    std::vector<ExNote> out;
    const int totalBars = static_cast<int>(prog.size());
    for (int b = 0; b < totalBars; ++b) {
        if (b < fromBar || b >= toBar) { out.push_back(rest(kBar)); continue; }
        const Tones t = tones(prog[b]);
        const Note deg[4] = {transpose(t.root, 12), t.fifth, t.third, t.fifth};
        for (int k = 0; k < 8; ++k) out.push_back({deg[k % 4], 0.25});
    }
    return out;
}

inline void route(Track& track, std::initializer_list<uint16_t> ch, std::initializer_list<float> g) {
    track.channels.assign(ch.begin(), ch.end());
    track.gains.assign(g.begin(), g.end());
}

inline Song makeKaleidoscope() {
    const std::vector<Chord> prog = fullProgression();

    // 各变奏的旋律（每段 16 小节 = 32s）
    std::vector<std::vector<ExNote>> variations(11);
    variations[0]  = theme(); append(variations[0], theme());
    variations[1]  = flowing(); append(variations[1], flowing());
    variations[2]  = retimed(theme(), 0.5); append(variations[2], retimed(theme(), 0.5));
    append(variations[2], retimed(theme(), 0.5)); append(variations[2], retimed(theme(), 0.5));
    variations[3]  = retimed(theme(), 2.0);
    variations[4]  = invert(theme()); append(variations[4], invert(theme()));
    variations[5]  = minor(); append(variations[5], minor());
    variations[6]  = theme(); append(variations[6], theme());          // 托卡塔之上
    variations[7]  = theme(); append(variations[7], theme());          // 卡农之上
    variations[8]  = retimed(theme(), 2.0);                            // 圣咏之上
    variations[9]  = bright(); append(variations[9], bright());
    variations[10] = transposed(theme(), 12); append(variations[10], transposed(theme(), 12));

    const float gains[11] = {0.85f, 0.90f, 0.90f, 0.95f, 0.95f, 0.90f,
                             1.00f, 0.95f, 1.00f, 1.05f, 1.10f};

    std::vector<ExNote> lead;
    for (int v = 0; v < 11; ++v) append(lead, scaled(variations[v], gains[v]));
    append(lead, scaled(codaLead(), 0.95f));

    // 卡农声部（变奏 7）：延迟 2 小节，在下方四度模仿主题头
    std::vector<ExNote> canon;
    canon.push_back(rest(224.0 + 4.0));
    append(canon, transposed(theme(), -5));
    canon.push_back(rest(140.0));   // 补足到 384s

    std::vector<ExNote> arp = arpeggios(prog, 96, 112);
    std::vector<ExNote> counter = canon;

    const float musGain = 0.80f;
    std::vector<ExNote> bass = bassLine(prog);
    std::vector<ExNote> harm = harmonyLine(prog);
    for (auto& n : bass) n.gain *= musGain;
    for (auto& n : harm) n.gain *= musGain;

    for (auto& n : counter) n.gain *= 0.55f;
    for (auto& n : arp)     n.gain *= 0.45f;

    Timbre leadTb; leadTb.wave = Wave::Saw;     leadTb.partials = 8;
    Timbre cntTb;  cntTb.wave  = Wave::Soft;
    Timbre bassTb; bassTb.wave = Wave::Triangle; bassTb.partials = 6;
    Timbre harmTb; harmTb.wave = Wave::Soft;
    Timbre arpTb;  arpTb.wave  = Wave::Pulse25; arpTb.partials = 8;

    Track leadT; leadT.notes = lead; leadT.timbre = leadTb;
    leadT.highpass = 160.0; leadT.pan = 0.50; leadT.width = 0.5;

    Track cntT; cntT.notes = counter; cntT.timbre = cntTb;
    cntT.lowpass = 2500.0; cntT.pan = 0.25; cntT.width = 0.4; cntT.offset = 0.012;

    Track bassT; bassT.notes = bass; bassT.timbre = bassTb;
    bassT.lowpass = 800.0; bassT.pan = 0.50; bassT.width = 0.0;

    Track harmT; harmT.notes = harm; harmT.timbre = harmTb;
    harmT.lowpass = 4000.0; harmT.pan = 0.72; harmT.width = 0.6;

    Track arpT; arpT.notes = arp; arpT.timbre = arpTb;
    arpT.highpass = 500.0; arpT.pan = 0.62; arpT.width = 0.7;

    Song song;
    song.tracks = {leadT, cntT, bassT, harmT, arpT};
    return song;
}

} // namespace kaleidoscope

inline const Song kKaleidoscopeSong = kaleidoscope::makeKaleidoscope();
