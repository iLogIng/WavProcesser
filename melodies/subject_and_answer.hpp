#pragma once
#include "synth/Melody.hpp"
#include "synth/Note.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <utility>
#include <vector>

// 《问与答》(Subject and Answer)
// 一次以功能和声与对位法为骨架的写作练习：一个动机成为主题，在另一声部被模仿作答。
//
// 结构（A 小调 → C 大调 → 回到 A 小调），约 2'40"：
//   I.  呈示   主题（A 小调）在低八度被对位声部模仿；半终止收束
//   II. 模进   五度圈下行模进（i–iv–VII–III–VI–ii°–V–i），对位声部作延留音
//   III.转调   以共同和弦（Am = C 的 vi）转至关系大调 C；明亮主题
//   IV. 张力   拿坡里六和弦（♭II6）与副属和弦（V/V）推进，延留音制造切分
//   V.  再现   主题再现，皮卡迪三度结束（完全正格终止）
//
// 和声功能：主 T(i/iii/vi) → 下属 S(iv/ii/♭II) → 属 D(V/vii°/V·x) → 主；
// 声部进行：内声部取最近和弦音、倾向音就近解决、尽量反向；
// 对位：主题在第五/低八度作答，第二段用四音对一音的延留（切分）。
namespace subject_and_answer {

inline constexpr double kBar = 2.0;   // 4 拍 × 0.5s，共 80 小节 ≈ 160s

enum class Chord { Am, Dm, E, F, G, C, Bdim, Bb, B, A };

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
        case Chord::Am:   return {Note::A2,  Note::C4,  Note::E4};
        case Chord::Dm:   return {Note::D2,  Note::F3,  Note::A3};
        case Chord::E:    return {Note::E2,  Note::G3s, Note::B3};
        case Chord::F:    return {Note::F2,  Note::A3,  Note::C4};
        case Chord::G:    return {Note::G2,  Note::B3,  Note::D4};
        case Chord::C:    return {Note::C3,  Note::E4,  Note::G4};
        case Chord::Bdim: return {Note::B2,  Note::D4,  Note::F4};
        case Chord::Bb:   return {Note::A2s, Note::D4,  Note::F4};
        case Chord::B:    return {Note::B2,  Note::D4s, Note::F4s};
        case Chord::A:    return {Note::A2,  Note::C4s, Note::E4};
    }
    return {Note::A2, Note::C4, Note::E4};
}

inline ExNote rest(double seconds) { return ExNote{Note::Rest, seconds, 1.0f}; }

inline std::vector<ExNote> scaled(std::vector<ExNote> seq, float f) {
    for (auto& n : seq) n.gain *= f;
    return seq;
}

inline void append(std::vector<ExNote>& dst, const std::vector<ExNote>& src) {
    dst.insert(dst.end(), src.begin(), src.end());
}

// ── 和声进行（每小节一个和弦；罗马数字见注释） ───────────
inline std::vector<Chord> progression() {
    std::vector<Chord> p;
    p.insert(p.end(), {
        // I. 呈示  i–iv–V–i  |  VI–iv–V–i  |  i–iv–VII–III  |  VI–ii°–V–i
        Chord::Am, Chord::Dm, Chord::E,  Chord::Am,
        Chord::F,  Chord::Dm, Chord::E,  Chord::Am,
        Chord::Am, Chord::Dm, Chord::G,  Chord::C,
        Chord::F,  Chord::Bdim, Chord::E, Chord::Am,
        // II. 模进  五度圈下行：i–iv–VII–III–VI–ii°–V–i ×2
        Chord::Am, Chord::Dm, Chord::G,  Chord::C,
        Chord::F,  Chord::Bdim, Chord::E, Chord::Am,
        Chord::Dm, Chord::G,  Chord::C,  Chord::F,
        Chord::Bdim, Chord::E, Chord::Am, Chord::Am,
        // III. 转调  C 大调：I–IV–V–I | vi–ii–V–I | IV–V–V/vi–vi | ii–V–I–I
        Chord::C,  Chord::F,  Chord::G,  Chord::C,
        Chord::Am, Chord::Dm, Chord::G,  Chord::C,
        Chord::F,  Chord::G,  Chord::E,  Chord::Am,
        Chord::Dm, Chord::G,  Chord::C,  Chord::C,
        // IV. 张力  VI–♭II6–V–i | iv–V/V–V–i | VI–♭II6–V–i | iv–V–i–I(皮卡迪)
        Chord::F,  Chord::Bb, Chord::E,  Chord::Am,
        Chord::Dm, Chord::B,  Chord::E,  Chord::Am,
        Chord::F,  Chord::Bb, Chord::E,  Chord::Am,
        Chord::Dm, Chord::E,  Chord::Am, Chord::A,
        // V. 再现  i–iv–V–i | VI–iv–V–i | i–iv–VII–III | VI–iv–V–I
        Chord::Am, Chord::Dm, Chord::E,  Chord::Am,
        Chord::F,  Chord::Dm, Chord::E,  Chord::Am,
        Chord::Am, Chord::Dm, Chord::G,  Chord::C,
        Chord::F,  Chord::Dm, Chord::E,  Chord::A,
        // Coda：主题头增值再现，正格终止落定（皮卡迪）
        Chord::Dm, Chord::E,  Chord::Am, Chord::F,
        Chord::Dm, Chord::E,  Chord::A,  Chord::A,
    });
    return p;
}

// 尾声中主题头以增值形式回来，最后完全落定
inline std::vector<ExNote> leadCoda() {
    return {
        {Note::A4, 1.0}, {Note::B4, 0.5}, {Note::C5, 0.5},
        {Note::D5, 1.0}, {Note::E5, 0.5}, {Note::G4s, 0.5},
        {Note::A5, 2.0},
        {Note::F5, 1.0}, {Note::E5, 0.5}, {Note::D5, 0.5},
        {Note::C5, 1.0}, {Note::B4, 0.5}, {Note::A4, 0.5},
        {Note::G4s, 1.0}, {Note::B4, 0.5}, {Note::E5, 0.5},
        {Note::A5, 1.0}, {Note::E5, 0.5}, {Note::C5s, 0.5},
        {Note::A4, 2.0},
    };
}

inline std::vector<ExNote> counterCoda() {
    return {
        {Note::A3, 1.0}, {Note::F3, 1.0},
        {Note::E3, 2.0},
        {Note::A3, 2.0},
        {Note::C4, 2.0},
        {Note::D3, 2.0},
        {Note::E3, 2.0},
        {Note::C4s, 2.0},
        {Note::E3, 2.0},
    };
}

// 低音：慢段整小节长音，模进/张力段分解为根音+五度
inline std::vector<ExNote> bassLine(const std::vector<Chord>& prog) {
    std::vector<ExNote> out;
    for (std::size_t i = 0; i < prog.size(); ++i) {
        const Tones t = tones(prog[i]);
        const int section = static_cast<int>(i) / 16;
        if (section == 1 || section == 3) {
            out.push_back({t.root, 1.0});
            out.push_back({t.fifth, 1.0});
        } else {
            out.push_back({t.root, kBar});
        }
    }
    return out;
}

// 内声部：每小节取三度或五度中距离前一音最近者（最近进行原则）
inline std::vector<ExNote> harmonyLine(const std::vector<Chord>& prog) {
    std::vector<ExNote> out;
    int prev = static_cast<int>(Note::E4);
    for (Chord c : prog) {
        const Tones t = tones(c);
        const int cand[2] = {static_cast<int>(t.third), static_cast<int>(t.fifth)};
        const int chosen = std::abs(cand[0] - prev) <= std::abs(cand[1] - prev) ? cand[0] : cand[1];
        out.push_back({static_cast<Note>(chosen), kBar});
        prev = chosen;
    }
    return out;
}

// ── 主题与对位（每段 16 小节 = 32s） ────────────────────

// 主题：弱起下行级进轮廓，落在主音
inline std::vector<ExNote> subject() {
    return {
        {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::C5, 0.5}, {Note::B4, 0.5},
        {Note::A4, 1.0}, {Note::C5, 0.5}, {Note::D5, 0.5},
        {Note::B4, 0.5}, {Note::C5, 0.5}, {Note::B4, 0.5}, {Note::G4s, 0.5},
        {Note::A4, 2.0},
    };
}

inline std::vector<ExNote> leadSectionI() {
    std::vector<ExNote> v = subject();
    append(v, {
        {Note::C5, 0.5}, {Note::B4, 0.5}, {Note::A4, 0.5}, {Note::G4, 0.5},
        {Note::F4, 1.0}, {Note::A4, 0.5}, {Note::C5, 0.5},
        {Note::B4, 0.5}, {Note::A4, 0.5}, {Note::G4s, 0.5}, {Note::B4, 0.5},
        {Note::A4, 2.0},
    });
    append(v, {
        {Note::A4, 0.5}, {Note::B4, 0.5}, {Note::C5, 0.5}, {Note::D5, 0.5},
        {Note::E5, 1.0}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::B4, 0.5}, {Note::D5, 0.5}, {Note::G5, 1.0},
        {Note::E5, 2.0},
    });
    append(v, {
        {Note::F5, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::B4, 1.0}, {Note::A4, 0.5}, {Note::F4, 0.5},
        {Note::G4s, 0.5}, {Note::B4, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5},
        {Note::C5, 1.0}, {Note::A4, 1.0},
    });
    return v;   // 16 小节
}

inline std::vector<ExNote> leadSectionII() {
    return {
        {Note::A5, 1.0}, {Note::G5, 0.5}, {Note::F5, 0.5},
        {Note::E5, 1.0}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::B4, 1.0}, {Note::A4, 0.5}, {Note::G4, 0.5},
        {Note::F4, 1.0}, {Note::G4, 0.5}, {Note::E4, 0.5},
        {Note::A4, 0.5}, {Note::C5, 0.5}, {Note::F5, 0.5}, {Note::E5, 0.5},
        {Note::D5, 1.0}, {Note::B4, 0.5}, {Note::G4, 0.5},
        {Note::G4s, 1.0}, {Note::B4, 0.5}, {Note::E5, 0.5},
        {Note::A4, 2.0},
        {Note::D5, 1.0}, {Note::C5, 0.5}, {Note::A4, 0.5},
        {Note::B4, 1.0}, {Note::A4, 0.5}, {Note::G4, 0.5},
        {Note::E5, 1.0}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::A4, 0.5}, {Note::C5, 0.5}, {Note::F5, 0.5}, {Note::E5, 0.5},
        {Note::D5, 1.0}, {Note::F5, 0.5}, {Note::D5, 0.5},
        {Note::E5, 1.0}, {Note::B4, 0.5}, {Note::G4s, 0.5},
        {Note::A4, 1.0}, {Note::C5, 0.5}, {Note::E5, 0.5},
        {Note::A5, 2.0},
    };   // 16 小节
}

inline std::vector<ExNote> leadSectionIII() {
    return {
        {Note::G4, 0.5}, {Note::C5, 0.5}, {Note::E5, 0.5}, {Note::G5, 0.5},
        {Note::A4, 1.0}, {Note::C5, 0.5}, {Note::F5, 0.5},
        {Note::B4, 1.0}, {Note::D5, 0.5}, {Note::G5, 0.5},
        {Note::E5, 2.0},
        {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::C5, 0.5}, {Note::B4, 0.5},
        {Note::A4, 1.0}, {Note::F4, 0.5}, {Note::A4, 0.5},
        {Note::B4, 1.0}, {Note::D5, 0.5}, {Note::B4, 0.5},
        {Note::C5, 2.0},
        {Note::F5, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::B4, 1.0}, {Note::D5, 0.5}, {Note::G5, 0.5},
        {Note::G4s, 0.5}, {Note::B4, 0.5}, {Note::E5, 0.5}, {Note::G4s, 0.5},
        {Note::A4, 2.0},
        {Note::D5, 0.5}, {Note::F5, 0.5}, {Note::A5, 0.5}, {Note::G5, 0.5},
        {Note::F5, 1.0}, {Note::D5, 0.5}, {Note::B4, 0.5},
        {Note::E5, 1.0}, {Note::G5, 1.0},
        {Note::C6, 2.0},
    };   // 16 小节
}

inline std::vector<ExNote> leadSectionIV() {
    return {
        {Note::F5, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::D5, 1.0}, {Note::F5, 0.5}, {Note::A4s, 0.5},
        {Note::G4s, 1.0}, {Note::B4, 0.5}, {Note::E5, 0.5},
        {Note::A5, 2.0},
        {Note::D5, 0.5}, {Note::F5, 0.5}, {Note::A5, 0.5}, {Note::F5, 0.5},
        {Note::D5s, 1.0}, {Note::F5s, 0.5}, {Note::B4, 0.5},
        {Note::E5, 1.0}, {Note::G4s, 0.5}, {Note::B4, 0.5},
        {Note::C5, 1.0}, {Note::E5, 1.0},
        {Note::A5, 0.5}, {Note::G5, 0.5}, {Note::F5, 0.5}, {Note::E5, 0.5},
        {Note::D5, 1.5}, {Note::F5, 0.5},
        {Note::E5, 1.0}, {Note::B4, 0.5}, {Note::G4s, 0.5},
        {Note::A5, 2.0},
        {Note::A4, 0.5}, {Note::D5, 0.5}, {Note::F5, 0.5}, {Note::A5, 0.5},
        {Note::G4s, 1.0}, {Note::B4, 0.5}, {Note::E5, 0.5},
        {Note::E5, 1.0}, {Note::C5, 1.0},
        {Note::A5, 2.0},
    };   // 16 小节（含 ♭II6、V/V）
}

inline std::vector<ExNote> leadSectionV() {
    std::vector<ExNote> v = subject();
    append(v, {
        {Note::C5, 0.5}, {Note::B4, 0.5}, {Note::A4, 0.5}, {Note::G4, 0.5},
        {Note::F4, 1.0}, {Note::A4, 0.5}, {Note::D5, 0.5},
        {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::B4, 0.5}, {Note::G4s, 0.5},
        {Note::A4, 2.0},
    });
    append(v, {
        {Note::A4, 0.5}, {Note::B4, 0.5}, {Note::C5, 0.5}, {Note::D5, 0.5},
        {Note::E5, 1.0}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::B4, 0.5}, {Note::D5, 0.5}, {Note::G5, 1.0},
        {Note::E5, 2.0},
    });
    append(v, {
        {Note::F5, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5}, {Note::C5, 0.5},
        {Note::B4, 1.0}, {Note::A4, 0.5}, {Note::F4, 0.5},
        {Note::G4s, 0.5}, {Note::B4, 0.5}, {Note::E5, 0.5}, {Note::D5, 0.5},
        {Note::C5s, 1.0}, {Note::A4, 1.0},
    });
    return v;   // 16 小节，皮卡迪收束
}

// 对位声部：第二段以延留音（四音对一音）下行，其余作反向/模仿
inline std::vector<ExNote> counterSectionI() {
    return {
        rest(8.0),                                   // 让主题先行
        {Note::A3, 0.5}, {Note::C4, 0.5}, {Note::B3, 0.5}, {Note::A3, 0.5},   // 低八度模仿主题头
        {Note::G3, 0.5}, {Note::A3, 0.5}, {Note::E3, 1.0},
        {Note::F3, 0.5}, {Note::A3, 0.5}, {Note::G3, 0.5}, {Note::F3, 0.5},
        {Note::E3, 1.0}, {Note::G3s, 1.0},
        {Note::E3, 1.0}, {Note::A3, 1.0},
        {Note::F3, 1.0}, {Note::D3, 1.0},
        {Note::G3, 1.0}, {Note::B3, 1.0},
        {Note::C4, 2.0},
        {Note::A3, 2.0},
        {Note::F3, 2.0},
        {Note::E3, 2.0},
        {Note::E3, 1.0}, {Note::A3, 1.0},
    };
}

inline std::vector<ExNote> counterSectionII() {
    return {
        {Note::E4, 2.0}, {Note::D4, 2.0}, {Note::D4, 2.0}, {Note::C4, 2.0},
        {Note::C4, 2.0}, {Note::B3, 2.0}, {Note::B3, 2.0}, {Note::A3, 2.0},
        {Note::A3, 2.0}, {Note::G3, 2.0}, {Note::G3, 2.0}, {Note::F3, 2.0},
        {Note::F3, 2.0}, {Note::E3, 2.0}, {Note::E3, 2.0}, {Note::A3, 2.0},
    };
}

inline std::vector<ExNote> counterSectionIII() {
    return {
        {Note::E4, 2.0}, {Note::C4, 2.0}, {Note::D4, 2.0}, {Note::E4, 2.0},
        {Note::C4, 1.0}, {Note::E4, 1.0}, {Note::D4, 2.0},
        {Note::D4, 1.0}, {Note::B3, 1.0}, {Note::C4, 2.0},
        {Note::C4, 1.0}, {Note::A3, 1.0}, {Note::B3, 2.0},
        {Note::B3, 1.0}, {Note::G3s, 1.0}, {Note::A3, 2.0},
        {Note::F3, 2.0}, {Note::D4, 2.0}, {Note::C4, 2.0}, {Note::E4, 2.0},
    };
}

inline std::vector<ExNote> counterSectionIV() {
    return {
        {Note::A3, 2.0}, {Note::A3s, 2.0}, {Note::B3, 2.0}, {Note::A3, 2.0},
        {Note::A3, 1.0}, {Note::F3, 1.0}, {Note::F3s, 2.0},
        {Note::E3, 2.0}, {Note::E3, 1.0}, {Note::A3, 1.0},
        {Note::C4, 2.0}, {Note::D4, 2.0}, {Note::B3, 2.0}, {Note::A3, 2.0},
        {Note::F3, 2.0}, {Note::E3, 2.0}, {Note::E3, 2.0}, {Note::A3, 2.0},
    };
}

inline std::vector<ExNote> counterSectionV() {
    return {
        rest(8.0),
        {Note::A3, 0.5}, {Note::C4, 0.5}, {Note::B3, 0.5}, {Note::A3, 0.5},
        {Note::G3, 0.5}, {Note::A3, 0.5}, {Note::E3, 1.0},
        {Note::F3, 0.5}, {Note::A3, 0.5}, {Note::G3, 0.5}, {Note::F3, 0.5},
        {Note::E3, 1.0}, {Note::G3s, 1.0},
        {Note::E3, 1.0}, {Note::A3, 1.0},
        {Note::F3, 1.0}, {Note::D3, 1.0},
        {Note::G3, 1.0}, {Note::B3, 1.0},
        {Note::C4, 2.0},
        {Note::A3, 2.0},
        {Note::D3, 2.0},
        {Note::E3, 2.0},
        {Note::A3, 2.0},
    };
}

inline float sectionGain(int section) {
    switch (section) {
        case 0: return 0.85f;   // 呈示
        case 1: return 0.90f;   // 模进
        case 2: return 1.00f;   // 转调
        case 3: return 1.10f;   // 张力
        default: return 0.95f;  // 再现
    }
}

inline void route(Track& track, std::initializer_list<uint16_t> ch, std::initializer_list<float> g) {
    track.channels.assign(ch.begin(), ch.end());
    track.gains.assign(g.begin(), g.end());
}

inline Song makeSubjectAndAnswer() {
    const std::vector<Chord> prog = progression();

    std::vector<ExNote> lead, counter;
    const std::vector<ExNote> leadSec[5] = {leadSectionI(), leadSectionII(), leadSectionIII(),
                                            leadSectionIV(), leadSectionV()};
    const std::vector<ExNote> cntSec[5]  = {counterSectionI(), counterSectionII(), counterSectionIII(),
                                            counterSectionIV(), counterSectionV()};
    for (int s = 0; s < 5; ++s) {
        append(lead, scaled(leadSec[s], sectionGain(s)));
        append(counter, scaled(cntSec[s], sectionGain(s)));
    }
    // 尾声：让音乐真正落定，而不是戛然而止
    append(lead, scaled(leadCoda(), 0.90f));
    append(counter, scaled(counterCoda(), 0.90f));

    Track leadT;    leadT.notes = lead;                        route(leadT, {0, 1}, {1.00f, 1.00f});
    Track cntT;     cntT.notes = counter;                      route(cntT, {0}, {0.65f});
    Track bassT;    bassT.notes = bassLine(prog);              route(bassT, {0, 1}, {0.80f, 0.80f});
    Track harmT;    harmT.notes = harmonyLine(prog);           route(harmT, {1}, {0.55f});

    Song song;
    song.tracks = {leadT, cntT, bassT, harmT};
    return song;
}

} // namespace subject_and_answer

inline const Song kSubjectAndAnswerSong = subject_and_answer::makeSubjectAndAnswer();
