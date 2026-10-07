#pragma once
#include "still_water.hpp"

#include "synth/Melody.hpp"
#include "synth/Timbre.hpp"

#include <cstddef>

// 《静水 · 弦乐版》
// 复用《静水》的全部曲式与声部素材，仅将乐器换成弦乐：
//   - 主旋律：独奏小提琴（柔和锯齿 + 音高颤音）
//   - 低音：大提琴音区（同音色 + 低通）
//   - 铺底/八度：弦乐群（齐奏失谐 + 浅颤音）
//   - 以慢起音（弓起）与保持型包络体现持弓的连贯感
namespace still_water_violin {

inline Timbre stringTimbre() {
    Timbre t;
    t.wave          = Wave::SawSoft;   // 富谐波、滚降较陡
    t.partials      = 12;
    t.vibratoHz     = 5.3;
    t.vibratoCents  = 28.0;
    t.vibratoDelay  = 0.22;
    return t;
}

inline Song makeStillWaterViolin() {
    Song s = still_water::makeStillWater();

    Timbre solo = stringTimbre();

    Timbre section = solo;             // 弦乐群
    section.unison      = 3;
    section.detuneCents = 7.0f;
    section.vibratoCents = 12.0;

    // 弓起：慢起音、保持、缓落
    AdsrConfig bow; bow.attack = 0.090; bow.decay = 0.0; bow.sustain = 1.0; bow.release = 0.30;

    // 主旋律：独奏小提琴，居中略宽
    s.tracks[0].timbre = solo; s.tracks[0].envelope = bow;
    s.tracks[0].highpass = 180.0; s.tracks[0].lowpass = 7000.0; s.tracks[0].width = 0.6;
    // 低音：大提琴音区
    s.tracks[1].timbre = solo; s.tracks[1].envelope = bow;
    s.tracks[1].highpass = 90.0; s.tracks[1].lowpass = 1400.0; s.tracks[1].width = 0.2;
    // 铺底：弦乐群
    s.tracks[2].timbre = section; s.tracks[2].envelope = bow;
    s.tracks[2].highpass = 200.0; s.tracks[2].lowpass = 4200.0;
    // 高潮八度加厚：弦乐群
    s.tracks[3].timbre = section; s.tracks[3].envelope = bow;
    s.tracks[3].lowpass = 6000.0;
    // 余韵：独奏长音
    for (auto& e : s.tracks[4].events) {
        e.timbre   = solo;
        e.envelope = bow;
    }
    return s;
}

} // namespace still_water_violin

inline const Song kStillWaterViolinSong = still_water_violin::makeStillWaterViolin();
