#pragma once
#include "synth/Melody.hpp"
#include "synth/Note.hpp"

#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

// 《借来的时间》(Borrowed Time)
// 切分就是"向下一拍借一点时间"：抢在拍前发声，再把重音挪到弱位。
//
// 与《静水》相反，这里刻意压短时值、频繁使用 0.1/0.2 秒的短音与切分起音，
// 让节奏始终推着走。约 2'27"。
//
// 结构：
//   I.  起搏     —— 低音切分动机先立起来
//   II. 主题     —— 切分主旋律（D 小调）
//   III.岔流     —— 转向 F 大调，音型更密
//   IV. 逆拍     —— 高潮，反拍和弦与快速音型叠加
//   V.  回拨     —— 主旋律再现
//   VI. 松手     —— 切分逐渐松开，落回主音
namespace borrowed_time {

enum class Chord { Dm, Gm, F, C, A };

// 音级：0 根音 / 1 三度 / 2 五度，+3 表示升高八度
enum class Deg { Root, Third, Fifth, Root8, Third8, Fifth8 };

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
        case Chord::Dm: return {Note::D2, Note::F4,   Note::A4};
        case Chord::Gm: return {Note::G2, Note::A3s,  Note::D4};
        case Chord::F:  return {Note::F2, Note::A3,   Note::C4};
        case Chord::C:  return {Note::C3, Note::E4,   Note::G4};
        case Chord::A:  return {Note::A2, Note::C4s,  Note::E4};
    }
    return {Note::D2, Note::F4, Note::A4};
}

inline Note tone(Chord c, Deg d) {
    const Tones t = tones(c);
    switch (d) {
        case Deg::Root:   return t.root;
        case Deg::Third:  return t.third;
        case Deg::Fifth:  return t.fifth;
        case Deg::Root8:  return transpose(t.root, 12);
        case Deg::Third8: return transpose(t.third, 12);
        case Deg::Fifth8: return transpose(t.fifth, 12);
    }
    return t.root;
}

// 一小节内的一次击发：在小节内的偏移、音级、时值
struct Hit {
    double offset;   // 相对小节起点（秒）
    Deg    degree;
    double dur;
};

inline constexpr double kBar = 1.6;   // 4 拍 × 0.4s

// 把一条"小节内音型"铺成顺序音符序列（自动补休止以保证时间对齐）
inline void emitBar(std::vector<ExNote>& out, Chord chord, const std::vector<Hit>& pattern) {
    double cursor = 0.0;
    for (const auto& h : pattern) {
        if (h.offset > cursor) out.push_back({Note::Rest, h.offset - cursor});
        out.push_back({tone(chord, h.degree), h.dur});
        cursor = h.offset + h.dur;
    }
    if (kBar > cursor) out.push_back({Note::Rest, kBar - cursor});
}

// 低音：切分推动（0.3s 的抢拍跨过第一拍）
inline const std::vector<Hit>& bassPattern() {
    static const std::vector<Hit> p = {
        {0.0, Deg::Root, 0.2},
        {0.3, Deg::Root, 0.5},
        {0.9, Deg::Fifth, 0.3},
        {1.2, Deg::Root, 0.4},
    };
    return p;
}

// 反拍和弦：三度在左、五度在右，落在每个正拍的"后半拍"
inline const std::vector<Hit>& thirdStab() {
    static const std::vector<Hit> p = {
        {0.2, Deg::Third, 0.2},
        {1.0, Deg::Third, 0.2},
    };
    return p;
}
inline const std::vector<Hit>& fifthStab() {
    static const std::vector<Hit> p = {
        {0.6, Deg::Fifth, 0.2},
        {1.4, Deg::Fifth, 0.2},
    };
    return p;
}

// 八分音型：根-五-三-五-高八度-五-三-五
inline const std::vector<Hit>& arpPattern() {
    static const std::vector<Hit> p = {
        {0.0, Deg::Root,   0.2}, {0.2, Deg::Fifth,  0.2},
        {0.4, Deg::Third,  0.2}, {0.6, Deg::Fifth,  0.2},
        {0.8, Deg::Root8,  0.2}, {1.0, Deg::Fifth,  0.2},
        {1.2, Deg::Third,  0.2}, {1.4, Deg::Fifth,  0.2},
    };
    return p;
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

inline void append(std::vector<ExNote>& dst, const std::vector<ExNote>& src) {
    dst.insert(dst.end(), src.begin(), src.end());
}

// ── 主题 ───────────────────────────────────────────────
// 主旋律（8 小节，D 小调）：几乎每句都从弱起进入，重音后置
inline const std::vector<ExNote>& theme() {
    static const std::vector<ExNote> t = {
        rest(0.2), {Note::A4, 0.2}, {Note::D5, 0.4}, {Note::A4, 0.2}, {Note::F4, 0.4}, rest(0.2),
        rest(0.2), {Note::G4, 0.4}, {Note::A4s, 0.2}, {Note::G4, 0.4}, rest(0.2), {Note::D5, 0.2},
        rest(0.2), {Note::A4, 0.2}, {Note::C5s, 0.2}, {Note::E5, 0.2}, {Note::D5, 0.4}, {Note::C5s, 0.2}, {Note::A4, 0.2},
        {Note::D5, 0.4}, rest(0.2), {Note::A4, 0.4}, {Note::F4, 0.4}, rest(0.2),
        rest(0.2), {Note::D5, 0.2}, {Note::F5, 0.2}, {Note::E5, 0.2}, {Note::D5, 0.2}, {Note::C5, 0.2}, {Note::A4, 0.4},
        rest(0.2), {Note::G4, 0.2}, {Note::A4s, 0.2}, {Note::D5, 0.4}, {Note::C5, 0.2}, {Note::A4s, 0.4},
        rest(0.2), {Note::C5s, 0.2}, {Note::E5, 0.2}, {Note::A5, 0.4}, {Note::G5, 0.2}, {Note::E5, 0.4},
        {Note::D5, 0.2}, rest(0.2), {Note::A4, 0.4}, {Note::D5, 0.2}, {Note::F5, 0.4}, rest(0.2),
    };
    return t;
}

// 副题（8 小节，偏 F 大调）：更密、更跳
inline const std::vector<ExNote>& theme2() {
    static const std::vector<ExNote> t = {
        rest(0.2), {Note::C5, 0.2}, {Note::F5, 0.4}, {Note::C5, 0.2}, {Note::A4, 0.4}, rest(0.2),
        rest(0.2), {Note::G4, 0.2}, {Note::C5, 0.2}, {Note::E5, 0.2}, {Note::G5, 0.4}, {Note::E5, 0.2}, rest(0.2),
        rest(0.2), {Note::A4, 0.2}, {Note::D5, 0.2}, {Note::F5, 0.4}, {Note::E5, 0.2}, {Note::D5, 0.2}, rest(0.2),
        rest(0.2), {Note::C5s, 0.2}, {Note::E5, 0.2}, {Note::A5, 0.4}, {Note::G5, 0.2}, {Note::E5, 0.2}, rest(0.2),
        rest(0.2), {Note::F5, 0.2}, {Note::E5, 0.2}, {Note::C5, 0.2}, {Note::A4, 0.4}, {Note::C5, 0.2}, rest(0.2),
        rest(0.2), {Note::E5, 0.2}, {Note::G5, 0.4}, {Note::C6, 0.2}, {Note::A5, 0.4}, rest(0.2),
        rest(0.2), {Note::D5, 0.2}, {Note::G5, 0.2}, {Note::A5s, 0.4}, {Note::G5, 0.4}, {Note::D5, 0.2},
        rest(0.2), {Note::C5s, 0.2}, {Note::E5, 0.4}, {Note::A5, 0.4}, {Note::E5, 0.4},
    };
    return t;
}

// ── 全曲和声（每小节一个和弦） ─────────────────────────
inline void pushChords(std::vector<Chord>& dst, const std::vector<Chord>& src) {
    dst.insert(dst.end(), src.begin(), src.end());
}

inline std::vector<Chord> fullProgression() {
    const std::vector<Chord> t = {
        Chord::Dm, Chord::Gm, Chord::A, Chord::Dm,
        Chord::Dm, Chord::Gm, Chord::A, Chord::Dm,
    };
    const std::vector<Chord> t2 = {
        Chord::F, Chord::C, Chord::Dm, Chord::A,
        Chord::F, Chord::C, Chord::Gm, Chord::A,
    };
    std::vector<Chord> p;
    // I 起搏（8）
    pushChords(p, {Chord::Dm, Chord::Dm, Chord::Gm, Chord::Gm,
                   Chord::A,  Chord::A,  Chord::A,  Chord::Dm});
    // II 主题（20 = T×2 + 桥）
    pushChords(p, t); pushChords(p, t);
    pushChords(p, {Chord::Dm, Chord::A, Chord::Gm, Chord::A});
    // III 岔流（20 = T2×2 + 桥）
    pushChords(p, t2); pushChords(p, t2);
    pushChords(p, {Chord::F, Chord::C, Chord::A, Chord::A});
    // IV 逆拍（20 = T2 + T + 尾）
    pushChords(p, t2); pushChords(p, t);
    pushChords(p, {Chord::Dm, Chord::Gm, Chord::A, Chord::A});
    // V 回拨（16 = T×2）
    pushChords(p, t); pushChords(p, t);
    // VI 松手（8）
    pushChords(p, t);
    return p;
}

inline void route(Track& track, std::initializer_list<uint16_t> ch, std::initializer_list<float> g) {
    track.channels.assign(ch.begin(), ch.end());
    track.gains.assign(g.begin(), g.end());
}

inline Song makeBorrowedTime() {
    const std::vector<Chord> prog = fullProgression();
    const int bars = static_cast<int>(prog.size());

    // 低音：全程切分推动
    std::vector<ExNote> bass;
    for (Chord c : prog) emitBar(bass, c, bassPattern());

    // 反拍和弦：主题到回拨之间
    std::vector<ExNote> stabL, stabR;
    for (int i = 0; i < bars; ++i) {
        if (i >= 8 && i < 84) {
            emitBar(stabL, prog[i], thirdStab());
            emitBar(stabR, prog[i], fifthStab());
        } else {
            stabL.push_back(rest(kBar));
            stabR.push_back(rest(kBar));
        }
    }

    // 八分音型：中后段逐层叠加
    std::vector<ExNote> arp;
    for (int i = 0; i < bars; ++i) {
        const bool on = (i >= 16 && i < 28) || (i >= 36 && i < 68);
        if (on) emitBar(arp, prog[i], arpPattern());
        else arp.push_back(rest(kBar));
    }

    // 主旋律（逐段拼装）
    std::vector<ExNote> lead;
    lead.push_back(rest(9.6));                    // I：留出前 6 小节
    append(lead, {rest(0.2), {Note::A4, 0.2}, {Note::C5s, 0.4}, {Note::E5, 0.4}, {Note::A5, 0.4}});
    append(lead, {rest(0.2), {Note::D5, 0.4}, {Note::A4, 0.4}, {Note::F4, 0.4}, rest(0.2)});
    append(lead, theme());                        // II：主题 + 高八度主题 + 桥
    append(lead, transposed(theme(), 12));
    lead.push_back(rest(4 * kBar));
    append(lead, theme2());                       // III：副题 + 高八度副题 + 桥
    append(lead, transposed(theme2(), 12));
    lead.push_back(rest(4 * kBar));
    append(lead, transposed(theme2(), 12));       // IV：高八度副题 + 高八度主题 + 尾
    append(lead, transposed(theme(), 12));
    lead.push_back(rest(4 * kBar));
    append(lead, theme());                        // V：主题再现 ×2
    append(lead, theme());
    // VI：松开
    append(lead, {rest(0.2), {Note::A4, 0.4}, {Note::F4, 0.4}, {Note::E4, 0.4}, {Note::D4, 0.2}});
    lead.push_back(rest(3 * kBar));
    append(lead, {{Note::D5, 0.4}, {Note::A4, 0.4}, {Note::F4, 0.4}, {Note::D4, 0.4}});
    lead.push_back(rest(kBar));
    lead.push_back({Note::A4, kBar});
    lead.push_back({Note::D4, kBar});

    Track leadTrack;   leadTrack.notes = lead;   route(leadTrack, {0, 1}, {1.0f, 1.0f});
    Track bassTrack;   bassTrack.notes = bass;   route(bassTrack, {0, 1}, {0.80f, 0.80f});
    Track stabLTrack;  stabLTrack.notes = stabL; route(stabLTrack, {0}, {0.50f});
    Track stabRTrack;  stabRTrack.notes = stabR; route(stabRTrack, {1}, {0.50f});
    Track arpTrack;    arpTrack.notes = arp;     route(arpTrack, {0, 1}, {0.45f, 0.45f});

    Song song;
    song.tracks = {leadTrack, bassTrack, stabLTrack, stabRTrack, arpTrack};
    return song;
}

} // namespace borrowed_time

inline const Song kBorrowedTimeSong = borrowed_time::makeBorrowedTime();
