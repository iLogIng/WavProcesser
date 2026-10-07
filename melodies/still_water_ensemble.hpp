#pragma once
#include "still_water.hpp"

#include "synth/Melody.hpp"
#include "synth/Timbre.hpp"

#include <cmath>
#include <cstddef>

// 《静水 · 钢琴与弦乐三重奏》
//   钢琴：主旋律，音量居中且稳定（不做乐句起伏），在低音大提琴与高音小提琴之间起黏合；
//         敲击发声——起音后能量随时间衰减，靠力度（gain）控制强弱。
//   大提琴：低音声部（暗、厚、慢颤音）。
//   小提琴：中高音铺底与八度加厚（亮、快颤音）。
//   弦乐为拉弦发声——包络"渐入渐出"：慢起弓隆起再缓落（见 attackCurve/releaseCurve）。
namespace still_water_ensemble {

inline Timbre pianoTimbre() {
    Timbre t;
    const double B = 0.0004;   // 非谐性系数
    const float  amps[] = {1.00f, 0.60f, 0.40f, 0.27f, 0.19f, 0.14f,
                           0.10f, 0.075f, 0.055f, 0.040f, 0.030f, 0.022f};
    for (int n = 1; n <= 12; ++n) {
        const double ratio = static_cast<double>(n) * std::sqrt(1.0 + B * n * n);
        t.custom.push_back({ratio, amps[n - 1]});
    }
    t.spectralDecay     = 0.9;   // 慢段：逐分音高次衰减（钢琴的亮度衰减）
    t.spectralDecayTime = 1.8;
    t.spectralDecayFast     = 2.2;   // 快段：起音瞬间更亮地衰减（真实钢琴的"快衰"）
    t.spectralDecayFastTime = 0.18;
    t.spectralDecayFastMix  = 0.45;
    return t;   // 单弦、无齐奏失谐，避免弦乐群的味道
}

inline Timbre violinTimbre() {
    Timbre t;
    t.wave          = Wave::SawSoft;
    t.partials      = 14;      // 更亮
    t.vibratoHz     = 5.5;
    t.vibratoCents  = 24.0;
    t.vibratoDelay  = 0.22;
    return t;
}

inline Timbre celloTimbre() {
    Timbre t;
    t.wave          = Wave::SawSoft;
    t.partials      = 13;      // 更厚实
    t.unison        = 2;       // 齐奏微失谐：更丰厚
    t.detuneCents   = 2.5f;
    t.vibratoHz     = 4.5;
    t.vibratoCents  = 16.0;
    t.vibratoDelay  = 0.30;
    return t;
}

inline Song makeStillWaterEnsemble() {
    Song s = still_water::makeStillWater();

    const Timbre piano  = pianoTimbre();
    const Timbre violin = violinTimbre();
    const Timbre cello  = celloTimbre();

    // 钢琴：短 S 起音（槌击）→ 峰后持续衰减到近零（无平台 sustain），避免电子式延音
    AdsrConfig pianoEnv;
    pianoEnv.attack = 0.025; pianoEnv.attackCurve = 3.0;
    pianoEnv.decay  = 2.0;   pianoEnv.decayCurve  = 2.0;
    pianoEnv.sustain = 0.0;  pianoEnv.release = 0.40; pianoEnv.releaseCurve = 3.0;
    // 小提琴：更长的 S 起音（减少突兀感）、保持、S 收音
    AdsrConfig violinEnv;
    violinEnv.attack = 0.50; violinEnv.attackCurve = 3.0;
    violinEnv.decay  = 1.2;  violinEnv.sustain = 0.35;
    violinEnv.release = 1.00; violinEnv.releaseCurve = 3.0;
    // 大提琴：更长的 S 起音 + 高保持，做连续、密铺的底色
    AdsrConfig celloEnv;
    celloEnv.attack = 0.70; celloEnv.attackCurve = 3.0;
    celloEnv.decay  = 0.0;  celloEnv.sustain = 0.95;
    celloEnv.release = 0.90; celloEnv.releaseCurve = 2.0;

    // 方法 A：钢琴主旋律降八度（落进中音区），小提琴铺底/八度升八度，分层为
    // 大提琴(低) – 钢琴(中) – 小提琴(高)。
    for (auto& n : s.tracks[0].notes) {          // 0. 主旋律 -> 钢琴（降八度）
        n.note = still_water::transpose(n.note, -12);
        n.gain *= 0.85f;
    }
    s.tracks[0].timbre = piano;
    s.tracks[0].envelope = pianoEnv;
    s.tracks[0].lowpass = 6500.0;
    s.tracks[0].width = 0.55;
    s.tracks[0].offset = 0.035;   // 弦乐略早、钢琴稍后进入

    for (auto& n : s.tracks[3].notes) n.note = still_water::transpose(n.note, 12);   // 八度加厚升八度
    for (auto& e : s.tracks[2].events) e.note = still_water::transpose(e.note, 12);  // 铺底升八度

    // 1. 低音 -> 大提琴：把低音铺成连续、密铺的底色
    s.tracks[1].timbre = cello;
    s.tracks[1].envelope = celloEnv;
    s.tracks[1].highpass = 80.0;
    s.tracks[1].lowpass = 1800.0;
    s.tracks[1].width = 0.20;
    for (auto& g : s.tracks[1].gains) g *= 0.40f;
    // 音符延长，使释放与下一个低音交叠（legato），底色不断层、更有层次
    {
        std::vector<NoteEvent> ev = synth_event::eventsFromNotes(s.tracks[1].notes);
        for (auto& e : ev) e.duration += 1.00;
        s.tracks[1].events = std::move(ev);
    }

    // 2. 铺底（三度/五度）-> 小提琴（背景氛围，再压低；微交叠更有层次）
    s.tracks[2].timbre = violin;
    s.tracks[2].envelope = violinEnv;
    s.tracks[2].highpass = 200.0;
    s.tracks[2].lowpass = 4200.0;
    for (auto& e : s.tracks[2].events) { e.gain *= 0.35f; e.duration += 0.40; }

    // 3. 高潮八度加厚 -> 小提琴（背景氛围，再压低；微交叠）
    s.tracks[3].timbre = violin;
    s.tracks[3].envelope = violinEnv;
    s.tracks[3].lowpass = 6000.0;
    for (auto& g : s.tracks[3].gains) g *= 0.34f;
    {
        std::vector<NoteEvent> ev = synth_event::eventsFromNotes(s.tracks[3].notes);
        for (auto& e : ev) e.duration += 0.40;
        s.tracks[3].events = std::move(ev);
    }

    // 4. 余韵 -> 小提琴渐起渐落（背景）
    for (auto& e : s.tracks[4].events) {
        e.timbre = violin;
        e.envelope = violinEnv;
        e.gain *= 0.35f;
    }

    // 整体电平上调
    const float master = 1.25f;
    for (auto& tr : s.tracks) {
        for (auto& g : tr.gains)  g *= master;
        for (auto& n : tr.notes)  n.gain *= master;
        for (auto& e : tr.events) e.gain *= master;
    }

    return s;
}

} // namespace still_water_ensemble

inline const Song kStillWaterEnsembleSong = still_water_ensemble::makeStillWaterEnsemble();
