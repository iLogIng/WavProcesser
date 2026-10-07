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

// 大提琴：**有走向的低音线**（根音 + 五度 + 走动），II/III/V 提供地基与推进；
// VI 段短暂接过旋律（cantabile 男高音声部，角色轮换）；VII 段与小提琴合流铺底。
inline std::vector<NoteEvent> celloPart() {
    const auto prog = still_water::progression();
    std::vector<NoteEvent> ev;
    double cursor = 0.0;

    AdsrConfig soloEnv;   // 歌唱性
    soloEnv.attack = 0.35; soloEnv.attackCurve = 2.0;
    soloEnv.decay  = 0.40; soloEnv.sustain = 0.75;
    soloEnv.release = 0.70; soloEnv.releaseCurve = 2.0;

    // VI 独奏：主题头的增值/下行，落到大提琴音区
    const ExNote solo[] = {
        {Note::A2, 2.0}, {Note::C3, 2.0}, {Note::B2, 2.0}, {Note::A2, 2.0},
        {Note::F2, 2.0}, {Note::E2, 2.0}, {Note::A2, 6.0},
    };

    const auto push = [&](Note n, double start, double dur, float g) {
        NoteEvent e; e.note = n; e.start = start; e.duration = dur; e.gain = g;
        ev.push_back(e);
    };

    for (int i = 0; i < static_cast<int>(prog.size()); ++i) {
        const auto t = still_water::tones(prog[i].chord);
        const double s = prog[i].seconds;

        if (i >= 68 && i < 76) {           // VI：大提琴独奏（小提琴休止）
            const int k = i - 68;
            if (k < static_cast<int>(sizeof(solo) / sizeof(solo[0]))) {
                NoteEvent e;
                e.note = solo[k].note; e.start = cursor; e.duration = solo[k].seconds;
                e.gain = 0.95f; e.envelope = soloEnv;
                ev.push_back(e);
            }
            cursor += s;
            continue;
        }

        const Note root  = t.root;
        const Note fifth = still_water::transpose(root, 7);
        const bool active = (i >= 24 && i < 56);   // III–IV：低音轻微"摇荡"，仍是铺底

        if (active) {
            push(root,  cursor,           s * 0.5, 0.85f);
            push(fifth, cursor + s * 0.5, s * 0.5, 0.78f);
        } else {
            push(root, cursor, s, 0.9f);           // 全音符根音：地基长音（含 VII 合流）
        }
        cursor += s;
    }
    return ev;
}

// 小提琴：**中景——独立副旋律 / 对位**
//   I 休止；II/III/V 在**钢琴休止处对话应答**；IV 奏与钢琴**反向**的活跃副旋律；
//   VI 休止（让位给大提琴独奏）；VII 与小提琴... 连续融入背景。
//   音区 G4–D5；就近取和弦音并合并同音（tie）消除重复起音。
inline std::vector<ExNote> violinLine() {
    const auto prog = still_water::progression();
    const int n = static_cast<int>(prog.size());

    std::vector<ExNote> out;
    int prev = 69;      // A4（新音区 E4–D#5 的中心）
    int lastEmit = -2;
    int ans = 0;        // 已回答次数（用于有界起伏的相位）
    for (int i = 0; i < n; ++i) {
        const auto t = still_water::tones(prog[i].chord);
        const double s = prog[i].seconds;

        enum Role { Rest, Dialogue, Active, Blend };
        Role role;
        if (i < 8)                                          role = Rest;        // I
        else if ((i >= 8 && i < 40) || (i >= 56 && i < 68)) role = Dialogue;    // II,III,V
        else if (i >= 40 && i < 56)                         role = Active;      // IV
        else if (i >= 68 && i < 76)                         role = Rest;        // VI（大提琴独奏）
        else                                                role = Blend;       // VII
        // 休止也要占位，保持整条轨的时间对齐（否则 eventsFromNotes 会把后续音提前）
        if (role == Rest) { out.push_back({Note::Rest, s}); lastEmit = i; continue; }

        // 候选：三度/五度/根音各升八度，折进整八度窗口 **[E4, D#5]**（比原先下移 3 个半音，
        // 高音不再突出；每个音级只落一次，避免"折叠过头"造成大跳）。
        const Note cand[3] = {
            foldTo(still_water::transpose(t.third, 12), 64, 75),
            foldTo(still_water::transpose(t.fifth, 12), 64, 75),
            foldTo(still_water::transpose(t.root,  12), 64, 75),
        };
        const auto nearestTo = [&](int p, int skip) -> int {
            int best = -1, bd = 9999;
            for (int k = 0; k < 3; ++k) {
                if (k == skip) continue;
                const int d = std::abs(static_cast<int>(cand[k]) - p);
                if (d < bd) { bd = d; best = k; }
            }
            return best;
        };

        if (role == Active) {
            // 同 slot 两音：都取"离前音最近"者，保证平滑
            const int k1 = nearestTo(prev, -1);
            const int k2 = nearestTo(static_cast<int>(cand[k1]), k1);
            out.push_back({cand[k1], s * 0.5});
            out.push_back({cand[k2], s * 0.5});
            prev = static_cast<int>(cand[k2]);
            lastEmit = i;
        } else {   // Dialogue / Blend
            // 对话：逢双 slot 留白，逢单 slot 应答（与钢琴一问一答的留白）
            if (role == Dialogue && (i % 2 == 0)) { out.push_back({Note::Rest, s}); lastEmit = i; continue; }

            // 有界旋律起伏 + 更强的跳进：目标在 A4 上下做明显的正弦摆动；
            // 取**目标方向上最远的和弦音**（跳跃不超过大六度 9 半音）——由小提琴提供"跃动"。
            int bestK = -1;
            if (role == Dialogue) {
                const int target = 69 + static_cast<int>(std::lround(5.0 * std::sin(synth_timbre::kTwoPi * ans / 4.0)));
                for (int k = 0; k < 3; ++k) {
                    const int move = static_cast<int>(cand[k]) - prev;
                    if (target >= prev) {
                        if (move >= 0 && move <= 5 && (bestK < 0 || cand[k] > cand[bestK])) bestK = k;
                    } else {
                        if (move <= 0 && move >= -5 && (bestK < 0 || cand[k] < cand[bestK])) bestK = k;
                    }
                }
            }
            if (bestK < 0) bestK = nearestTo(prev, -1);        // Blend 或该方向无候选 → 就近
            const Note pick = cand[bestK];
            if (lastEmit == i - 1 && !out.empty() && out.back().note == pick && out.back().note != Note::Rest) {
                out.back().seconds += s;
            } else {
                out.push_back({pick, s});
            }
            prev = static_cast<int>(pick);
            lastEmit = i;
            ++ans;
        }
    }
    return out;
}

inline Song makeStillWaterOrchestral() {
    const auto prog = still_water::progression();

    Timbre piano  = still_water_ensemble::pianoTimbre();
    Timbre violin = still_water_ensemble::violinTimbre();
    violin.partials = 10;         // 减少高次，线条更聚拢、不尖
    violin.vibratoCents = 10.0;   // 保留揉弦，但更收敛
    Timbre cello  = still_water_ensemble::celloTimbre();

    // 钢琴：敲击型（快起音、先慢后快衰减、S 收音）
    AdsrConfig pianoEnv;
    pianoEnv.attack = 0.025; pianoEnv.attackCurve = 3.0;
    pianoEnv.decay  = 2.0;   pianoEnv.decayCurve  = 2.0;
    pianoEnv.sustain = 0.0;  pianoEnv.release = 0.40; pianoEnv.releaseCurve = 3.0;
    // 小提琴：拉弦副旋律（中起音能"说话"；峰后较快回落到较低电平，不停在高位）
    AdsrConfig vlnEnv;
    vlnEnv.attack = 0.30; vlnEnv.attackCurve = 2.2;
    vlnEnv.decay  = 0.55; vlnEnv.decayCurve = 2.0; vlnEnv.sustain = 0.45;
    vlnEnv.release = 0.80; vlnEnv.releaseCurve = 2.5;
    // 大提琴：铺底（慢起弓 + 高保持，连绵托底）
    AdsrConfig vcEnv;
    vcEnv.attack = 0.45; vcEnv.attackCurve = 2.5;
    vcEnv.decay  = 0.30; vcEnv.sustain = 0.82;
    vcEnv.release = 0.90; vcEnv.releaseCurve = 2.0;

    Song song;

    // 钢琴右手：主旋律（前景，音量最强）
    Track mel;
    mel.notes = pianoMelody();
    mel.timbre = piano; mel.envelope = pianoEnv;
    mel.lowpass = 6500.0; mel.width = 0.5;
    for (auto& n : mel.notes) n.gain *= 1.20f;
    song.tracks.push_back(std::move(mel));

    // 钢琴左手：分解和弦伴奏（略早进入以托住旋律）
    Track fig;
    fig.events = pianoFiguration();
    fig.timbre = piano; fig.envelope = pianoEnv;
    fig.lowpass = 3200.0; fig.width = 0.35;
    for (auto& n : fig.events) n.gain *= 0.81f;   // 伴奏 ~0.34，退居其次
    song.tracks.push_back(std::move(fig));

    // 小提琴：对话式副旋律 / 柔和的背景融入（事件轨 + 连奏交叠）
    Track vln;
    vln.timbre = violin; vln.envelope = vlnEnv;
    vln.highpass = 220.0; vln.lowpass = 2900.0; vln.width = 0.6;
    {
        std::vector<NoteEvent> ev = synth_event::eventsFromNotes(violinLine());
        for (auto& e : ev) { e.duration += 0.5; e.gain *= 0.40f; }
        vln.events = std::move(ev);
    }
    song.tracks.push_back(std::move(vln));

    // 大提琴：有走向的低音线（含 VI 独奏、VII 合流）
    Track vc;
    vc.timbre = cello; vc.envelope = vcEnv;
    vc.highpass = 70.0; vc.lowpass = 1800.0; vc.width = 0.2;
    vc.events = celloPart();
    for (auto& e : vc.events) {
        e.gain *= 0.61f;                        // 铺底 ~0.55，退居背景
        if (e.duration >= 1.5) e.duration += 0.5;   // 长音交叠
    }
    song.tracks.push_back(std::move(vc));

    // 整体电平
    const float master = 1.0f;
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
