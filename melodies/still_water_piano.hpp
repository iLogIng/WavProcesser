#pragma once
#include "still_water.hpp"

#include "synth/Melody.hpp"
#include "synth/Timbre.hpp"

#include <cmath>
#include <cstddef>

// 《静水 · 钢琴版》
// 复用《静水》的全部曲式与声部素材，仅将乐器换成钢琴音色：
//   - 加性合成 + 轻微非谐分音（f_n = n·√(1+B·n²)，B≈4e-4）模拟钢琴弦的不完全谐性
//   - spectralDecay 简写让高次谐波随时间更快衰减（钢琴的亮度衰减）
//   - 逐声部按音区做低通/宽度调校（低音更沉、主旋律居中）
namespace still_water_piano {

inline Timbre pianoTimbre() {
    Timbre t;
    const double B = 0.0004;   // 非谐性系数
    const float  amps[] = {1.00f, 0.55f, 0.35f, 0.22f, 0.14f, 0.10f, 0.07f, 0.05f};
    for (int n = 1; n <= 8; ++n) {
        const double ratio = static_cast<double>(n) * std::sqrt(1.0 + B * n * n);
        t.custom.push_back({ratio, amps[n - 1]});
    }
    t.spectralDecay     = 1.0;   // 高次衰减更快
    t.spectralDecayTime = 2.0;   // 基准时间常数（秒）
    return t;
}

inline Song makeStillWaterPiano() {
    Song s = still_water::makeStillWater();

    const Timbre piano = pianoTimbre();
    AdsrConfig env; env.attack = 0.006; env.decay = 1.6; env.sustain = 0.35; env.release = 0.35;

    for (auto& tr : s.tracks) {
        tr.timbre   = piano;
        tr.envelope = env;
    }

    // 主旋律：居中、略宽
    s.tracks[0].lowpass = 5500.0; s.tracks[0].width = 0.55;
    // 低音：更沉、收窄
    s.tracks[1].lowpass = 1000.0; s.tracks[1].width = 0.15;
    // 铺底（钢琴和弦）：中频
    s.tracks[2].lowpass = 3500.0;
    // 高潮八度加厚
    s.tracks[3].lowpass = 5500.0;
    // 余韵：统一为钢琴长音
    for (auto& e : s.tracks[4].events) {
        e.timbre   = piano;
        e.envelope = env;
    }
    return s;
}

} // namespace still_water_piano

inline const Song kStillWaterPianoSong = still_water_piano::makeStillWaterPiano();
