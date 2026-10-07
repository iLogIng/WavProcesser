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
    const float  amps[] = {1.00f, 0.55f, 0.35f, 0.22f, 0.14f, 0.10f, 0.07f, 0.05f};
    for (int n = 1; n <= 8; ++n) {
        const double ratio = static_cast<double>(n) * std::sqrt(1.0 + B * n * n);
        t.custom.push_back({ratio, amps[n - 1]});
    }
    t.spectralDecay     = 1.0;
    t.spectralDecayTime = 2.0;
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

    // 钢琴：敲击型——起音后衰减（0.85 1 -> 能量渐小），靠力度控制
    AdsrConfig pianoEnv; pianoEnv.attack = 0.006; pianoEnv.decay = 2.5;
    pianoEnv.sustain = 0.22; pianoEnv.release = 0.55;
    // 弦乐：拉弦型——慢起弓隆起（渐入）再缓落（渐出），sustain 落在 0.7 附近
    AdsrConfig bowEnv;   bowEnv.attack = 0.35; bowEnv.attackCurve = 2.2;
    bowEnv.decay = 0.25; bowEnv.sustain = 0.72; bowEnv.release = 0.70; bowEnv.releaseCurve = 1.4;

    // 0. 主旋律 -> 钢琴（音量居中且稳定）
    for (auto& n : s.tracks[0].notes) n.gain *= 0.85f;
    s.tracks[0].timbre = piano;
    s.tracks[0].envelope = pianoEnv;
    s.tracks[0].lowpass = 6500.0;
    s.tracks[0].width = 0.55;

    // 1. 低音 -> 大提琴
    s.tracks[1].timbre = cello;
    s.tracks[1].envelope = bowEnv;
    s.tracks[1].highpass = 80.0;
    s.tracks[1].lowpass = 1400.0;
    s.tracks[1].width = 0.20;

    // 2. 铺底（三度/五度）-> 小提琴
    s.tracks[2].timbre = violin;
    s.tracks[2].envelope = bowEnv;
    s.tracks[2].highpass = 200.0;
    s.tracks[2].lowpass = 4200.0;

    // 3. 高潮八度加厚 -> 小提琴
    s.tracks[3].timbre = violin;
    s.tracks[3].envelope = bowEnv;
    s.tracks[3].lowpass = 6000.0;

    // 4. 余韵 -> 小提琴渐起渐落
    for (auto& e : s.tracks[4].events) {
        e.timbre = violin;
        e.envelope = bowEnv;
    }

    return s;
}

} // namespace still_water_ensemble

inline const Song kStillWaterEnsembleSong = still_water_ensemble::makeStillWaterEnsemble();
