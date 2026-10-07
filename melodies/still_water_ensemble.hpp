#pragma once
#include "still_water.hpp"
#include "still_water_piano.hpp"
#include "still_water_violin.hpp"

#include "synth/Melody.hpp"
#include "synth/Timbre.hpp"

#include <cmath>
#include <cstddef>
#include <vector>

// 《静水 · 钢琴与弦乐》
//   主旋律：钢琴（擅长大跳与颗粒感）—— 圆润起音、长衰减（踏板感），
//           并做乐句力度呼吸，避免每个音都"一样响、硬发"。
//   铺底：弦乐（大提琴低音 + 弦乐群铺底/加厚）—— 慢起弓的"隆起"包络，
//         起音柔和、达峰后缓落，不再是一记硬音。
namespace still_water_ensemble {

inline constexpr double kPi = 3.14159265358979323846;

// 弦乐群：慢起弓、齐奏失谐、浅颤音
inline Timbre stringsTimbre() {
    Timbre t;
    t.wave          = Wave::SawSoft;
    t.partials      = 12;
    t.unison        = 3;
    t.detuneCents   = 6.0f;
    t.vibratoHz     = 5.0;
    t.vibratoCents  = 14.0;
    t.vibratoDelay  = 0.30;
    return t;
}

// 乐句力度呼吸：约 period 秒一循环，在 [lo,hi] 之间起伏（0/1 端为低，中点最高）
inline void applyPhraseGain(std::vector<ExNote>& notes, double period, float lo, float hi) {
    double t = 0.0;
    for (auto& n : notes) {
        const double ph  = std::fmod(t / period, 1.0);
        const double arc = 0.5 * (1.0 - std::cos(2.0 * kPi * ph));
        n.gain *= static_cast<float>(lo + (hi - lo) * arc);
        t += n.seconds;
    }
}

inline Song makeStillWaterEnsemble() {
    Song s = still_water::makeStillWater();

    const Timbre piano  = still_water_piano::pianoTimbre();
    const Timbre string = stringsTimbre();

    // 钢琴：圆润起音 + 长衰减（踏板）；弦乐：慢起弓的隆起包络
    AdsrConfig pianoEnv; pianoEnv.attack = 0.012; pianoEnv.decay = 2.5; pianoEnv.sustain = 0.25; pianoEnv.release = 0.60;
    AdsrConfig stringEnv; stringEnv.attack = 0.40; stringEnv.decay = 0.30; stringEnv.sustain = 0.80; stringEnv.release = 0.80;

    // 0. 主旋律 -> 钢琴（乐句力度呼吸，起音不再一记到底）
    applyPhraseGain(s.tracks[0].notes, 14.0, 0.82f, 1.00f);
    s.tracks[0].timbre = piano;
    s.tracks[0].envelope = pianoEnv;
    s.tracks[0].lowpass = 6500.0;
    s.tracks[0].width = 0.55;

    // 1. 低音 -> 弦乐（大提琴音区）
    s.tracks[1].timbre = string;
    s.tracks[1].envelope = stringEnv;
    s.tracks[1].highpass = 80.0;
    s.tracks[1].lowpass = 1300.0;
    s.tracks[1].width = 0.20;

    // 2. 铺底 -> 弦乐群
    s.tracks[2].timbre = string;
    s.tracks[2].envelope = stringEnv;
    s.tracks[2].highpass = 180.0;
    s.tracks[2].lowpass = 4000.0;

    // 3. 高潮八度加厚 -> 弦乐群
    s.tracks[3].timbre = string;
    s.tracks[3].envelope = stringEnv;
    s.tracks[3].lowpass = 5500.0;

    // 4. 余韵 -> 弦乐渐起渐落
    for (auto& e : s.tracks[4].events) {
        e.timbre = string;
        e.envelope = stringEnv;
    }

    return s;
}

} // namespace still_water_ensemble

inline const Song kStillWaterEnsembleSong = still_water_ensemble::makeStillWaterEnsemble();
