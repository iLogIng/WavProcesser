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
    t.spectralDecay     = 0.8;   // 高音延时更长，避免高音尖锐
    t.spectralDecayTime = 2.2;
    t.unison            = 2;     // 同音多弦微失谐 → 拍频/厚度，避免衰减成单一正弦
    t.detuneCents       = 1.6f;
    return t;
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
    t.partials      = 10;      // 稍暗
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

    // 钢琴：短 S 起音 → 峰后"先慢后快"衰减（decayCurve>1）→ S 收音（缓出）
    AdsrConfig pianoEnv;
    pianoEnv.attack = 0.060; pianoEnv.attackCurve = 3.0;
    pianoEnv.decay  = 3.0;   pianoEnv.decayCurve  = 2.0;
    pianoEnv.sustain = 0.22; pianoEnv.release = 0.90; pianoEnv.releaseCurve = 3.0;
    // 弦乐：更长的 S 起音（波峰更晚）、保持更久，再 S 收音
    AdsrConfig bowEnv;
    bowEnv.attack = 0.35; bowEnv.attackCurve = 3.0;
    bowEnv.decay  = 1.2;  bowEnv.sustain = 0.35;
    bowEnv.release = 1.00; bowEnv.releaseCurve = 3.0;

    // 0. 主旋律 -> 钢琴（主角；略晚于弦乐起音，让弦乐先托住）
    for (auto& n : s.tracks[0].notes) n.gain *= 0.85f;
    s.tracks[0].timbre = piano;
    s.tracks[0].envelope = pianoEnv;
    s.tracks[0].lowpass = 6500.0;
    s.tracks[0].width = 0.55;
    s.tracks[0].offset = 0.035;   // 弦乐略早、钢琴稍后进入

    // 1. 低音 -> 大提琴（背景氛围，压低音量）
    s.tracks[1].timbre = cello;
    s.tracks[1].envelope = bowEnv;
    s.tracks[1].highpass = 80.0;
    s.tracks[1].lowpass = 1400.0;
    s.tracks[1].width = 0.20;
    for (auto& g : s.tracks[1].gains) g *= 0.48f;

    // 2. 铺底（三度/五度）-> 小提琴（背景氛围，压低音量）
    s.tracks[2].timbre = violin;
    s.tracks[2].envelope = bowEnv;
    s.tracks[2].highpass = 200.0;
    s.tracks[2].lowpass = 4200.0;
    for (auto& e : s.tracks[2].events) e.gain *= 0.5f;

    // 3. 高潮八度加厚 -> 小提琴（背景氛围，压低音量）
    s.tracks[3].timbre = violin;
    s.tracks[3].envelope = bowEnv;
    s.tracks[3].lowpass = 6000.0;
    for (auto& g : s.tracks[3].gains) g *= 0.48f;

    // 4. 余韵 -> 小提琴渐起渐落（背景）
    for (auto& e : s.tracks[4].events) {
        e.timbre = violin;
        e.envelope = bowEnv;
        e.gain *= 0.5f;
    }

    return s;
}

} // namespace still_water_ensemble

inline const Song kStillWaterEnsembleSong = still_water_ensemble::makeStillWaterEnsemble();
