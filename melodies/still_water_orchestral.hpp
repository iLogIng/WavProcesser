#pragma once
#include "still_water.hpp"
#include "still_water_ensemble.hpp"   // 复用钢琴/小提琴/大提琴音色

#include "synth/Melody.hpp"
#include "synth/Timbre.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

// 《静水 · 钢琴三重奏（分谱版）》
// 与前几版不同：这里**为每件乐器单独写分谱**，而不是把同一份乐谱换三种音色。
//
//   钢琴  ：右手主旋律（中音区 D3–C5，敲击型），左手 Alberti 式分解和弦伴奏
//   小提琴：长音 descant 副旋律（与低音反向）；高潮/渐升段高八度**叠奏**主题
//   大提琴：低音线条（根音为主，弱拍补五度；按段落变化密度），连奏交叠托底
//
// 分层音区：大提琴 E2–C3 / 钢琴 D3–C5 / 小提琴 G#4–G5。
namespace still_water_orchestral {

// —— 工具 ——

inline std::vector<double> slotStarts() {
    std::vector<double> s;
    double t = 0.0;
    for (const auto& sl : still_water::progression()) { s.push_back(t); t += sl.seconds; }
    return s;
}

inline Note foldTo(Note n, int lo, int hi) {
    if (n == Note::Rest) return n;
    int v = static_cast<int>(n);
    while (v < lo) v += 12;
    while (v > hi) v -= 12;
    return static_cast<Note>(v);
}

// 把主旋律按 slot 起点分组，便于分段调用
inline std::vector<std::vector<ExNote>> melodyBySlot(const std::vector<double>& starts, int nslots) {
    std::vector<std::vector<ExNote>> res(static_cast<std::size_t>(nslots));
    double t = 0.0;
    for (const auto& n : still_water::leadLine()) {
        int i = nslots - 1;
        while (i > 0 && t < starts[static_cast<std::size_t>(i)]) --i;
        res[static_cast<std::size_t>(i)].push_back(n);
        t += n.seconds;
    }
    return res;
}

// —— 分谱 ——

// 钢琴右手：主旋律降八度到中音区
inline std::vector<ExNote> pianoMelody() {
    std::vector<ExNote> out = still_water::leadLine();
    for (auto& n : out) n.note = still_water::transpose(n.note, -12);
    return out;
}

// 钢琴左手：Alberti 式分解和弦（中低音区 C3–B3）
inline std::vector<NoteEvent> pianoFiguration() {
    const auto prog = still_water::progression();
    std::vector<NoteEvent> ev;
    double cursor = 0.0;
    for (int i = 0; i < static_cast<int>(prog.size()); ++i) {
        const auto t = still_water::tones(prog[i].chord);
        const double s = prog[i].seconds;
        Note chord[3] = { foldTo(t.root, 48, 59), foldTo(t.third, 48, 59), foldTo(t.fifth, 48, 59) };
        std::sort(chord, chord + 3, [](Note a, Note b) { return static_cast<int>(a) < static_cast<int>(b); });
        const bool fig = (i >= 8 && i < 56) || i >= 76;
        if (fig) {
            const Note seq[4] = { chord[0], chord[1], chord[2], chord[1] };
            for (int k = 0; k < 4; ++k) {
                NoteEvent e;
                e.note = seq[k];
                e.start = cursor + s * static_cast<double>(k) / 4.0;
                e.duration = s * 0.22;
                e.gain = 0.42f;
                ev.push_back(e);
            }
        } else {
            NoteEvent a; a.note = chord[0]; a.start = cursor; a.duration = s * 0.9; a.gain = 0.34f;
            NoteEvent b; b.note = chord[2]; b.start = cursor; b.duration = s * 0.9; b.gain = 0.22f;
            ev.push_back(a);
            ev.push_back(b);
        }
        cursor += s;
    }
    return ev;
}

// 大提琴：低音线条（段落决定密度）
inline std::vector<ExNote> celloLine() {
    const auto prog = still_water::progression();
    std::vector<ExNote> out;
    for (int i = 0; i < static_cast<int>(prog.size()); ++i) {
        const auto t = still_water::tones(prog[i].chord);
        const double s = prog[i].seconds;
        const Note root  = t.root;
        const Note fifth = still_water::transpose(root, 7);
        const bool busy = (i >= 24 && i < 56);                 // III–IV：流动
        const bool med  = (i >= 8 && i < 24) || (i >= 56 && i < 68) || i >= 76;   // II、V、VII
        if (busy) {
            out.push_back({root, s * 0.5});
            out.push_back({fifth, s * 0.5});
        } else if (med) {
            out.push_back({root, s * 0.75});
            out.push_back({fifth, s * 0.25});
        } else {
            out.push_back({root, s});                          // I、VI：长音托底
        }
    }
    return out;
}

// 小提琴：**有留白的对话式副旋律**；IV/VI/VII 柔和融入背景（连续长音）。
//   - I 段休止（让钢琴独白）；
//   - II/III/V 段仅在**钢琴旋律休止的 slot** 应答（dialogue accompaniment）；
//   - IV/VI/VII 段持续发声，跨 slot 相连成连续句；
//   - 音区收窄到 G4–D5，就近取和弦音并合并同音（tie），消除每 slot 的重复起音。
inline std::vector<ExNote> violinLine() {
    const auto prog = still_water::progression();
    const int n = static_cast<int>(prog.size());
    const auto starts = slotStarts();
    const auto bySlot = melodyBySlot(starts, n);

    std::vector<ExNote> out;
    int prev = 72;      // C5
    int lastEmit = -2;
    for (int i = 0; i < n; ++i) {
        const auto t = still_water::tones(prog[i].chord);
        const double s = prog[i].seconds;

        enum Role { Rest, Dialogue, Blend };
        Role role;
        if (i < 8)                                   role = Rest;       // I
        else if ((i >= 8 && i < 40) || (i >= 56 && i < 68)) role = Dialogue;  // II,III,V
        else                                         role = Blend;      // IV,VI,VII
        if (role == Rest) continue;

        bool pianoActive = false;
        for (const auto& m : bySlot[static_cast<std::size_t>(i)]) {
            if (m.note != Note::Rest && m.seconds > 0.0) { pianoActive = true; break; }
        }
        if (role == Dialogue && pianoActive) continue;   // 留白：钢琴在唱时小提琴退让

        const Note c1 = foldTo(still_water::transpose(t.third, 12), 67, 74);
        const Note c2 = foldTo(still_water::transpose(t.fifth, 12), 67, 74);
        const Note pick = (std::abs(static_cast<int>(c1) - prev) <= std::abs(static_cast<int>(c2) - prev)) ? c1 : c2;

        if (lastEmit == i - 1 && !out.empty() && out.back().note == pick && out.back().note != Note::Rest) {
            out.back().seconds += s;          // 同音连接（连续句）
        } else {
            out.push_back({pick, s});
            prev = static_cast<int>(pick);
        }
        lastEmit = i;
    }
    return out;
}

inline Song makeStillWaterOrchestral() {
    const auto prog = still_water::progression();

    Timbre piano  = still_water_ensemble::pianoTimbre();
    Timbre violin = still_water_ensemble::violinTimbre();
    violin.vibratoCents = 16.0;   // 收敛揉弦，避免抢戏
    Timbre cello  = still_water_ensemble::celloTimbre();

    // 钢琴：敲击型（快起音、先慢后快衰减、S 收音）
    AdsrConfig pianoEnv;
    pianoEnv.attack = 0.025; pianoEnv.attackCurve = 3.0;
    pianoEnv.decay  = 2.0;   pianoEnv.decayCurve  = 2.0;
    pianoEnv.sustain = 0.0;  pianoEnv.release = 0.40; pianoEnv.releaseCurve = 3.0;
    // 小提琴：持续型拉弦（高保持、缓起落）——融入背景而非每和弦一涌
    AdsrConfig vlnEnv;
    vlnEnv.attack = 0.55; vlnEnv.attackCurve = 3.0;
    vlnEnv.decay  = 0.5;  vlnEnv.decayCurve = 2.0; vlnEnv.sustain = 0.7;
    vlnEnv.release = 1.2; vlnEnv.releaseCurve = 3.0;
    // 大提琴：更长的 S 起音 + 保持，连续底色
    AdsrConfig vcEnv;
    vcEnv.attack = 0.65; vcEnv.attackCurve = 3.0;
    vcEnv.decay  = 0.0;  vcEnv.sustain = 0.9;
    vcEnv.release = 0.9; vcEnv.releaseCurve = 2.0;

    Song song;

    // 钢琴右手：主旋律
    Track mel;
    mel.notes = pianoMelody();
    mel.timbre = piano; mel.envelope = pianoEnv;
    mel.lowpass = 6500.0; mel.width = 0.5;
    song.tracks.push_back(std::move(mel));

    // 钢琴左手：分解和弦伴奏（略早进入以托住旋律）
    Track fig;
    fig.events = pianoFiguration();
    fig.timbre = piano; fig.envelope = pianoEnv;
    fig.lowpass = 3200.0; fig.width = 0.35;
    for (auto& n : fig.events) n.gain *= 0.9f;
    song.tracks.push_back(std::move(fig));

    // 小提琴：对话式副旋律 / 柔和的背景融入（事件轨 + 连奏交叠）
    Track vln;
    vln.timbre = violin; vln.envelope = vlnEnv;
    vln.highpass = 220.0; vln.lowpass = 3800.0; vln.width = 0.6;
    {
        std::vector<NoteEvent> ev = synth_event::eventsFromNotes(violinLine());
        for (auto& e : ev) { e.duration += 0.5; e.gain *= 0.6f; }
        vln.events = std::move(ev);
    }
    song.tracks.push_back(std::move(vln));

    // 大提琴：低音，连奏交叠
    Track vc;
    vc.timbre = cello; vc.envelope = vcEnv;
    vc.highpass = 70.0; vc.lowpass = 1800.0; vc.width = 0.2;
    {
        std::vector<NoteEvent> ev = synth_event::eventsFromNotes(celloLine());
        for (auto& e : ev) e.duration += 0.8;   // 交叠，底色连绵
        vc.events = std::move(ev);
    }
    song.tracks.push_back(std::move(vc));

    // 整体电平
    const float master = 1.2f;
    for (auto& tr : song.tracks) {
        for (auto& g : tr.gains)  g *= master;
        for (auto& n : tr.notes)  n.gain *= master;
        for (auto& e : tr.events) e.gain *= master;
    }

    (void)prog;
    return song;
}

} // namespace still_water_orchestral

inline const Song kStillWaterOrchestralSong = still_water_orchestral::makeStillWaterOrchestral();
