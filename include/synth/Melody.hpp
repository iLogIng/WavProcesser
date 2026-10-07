#pragma once

#include "synth/Envelope.hpp"
#include "synth/Event.hpp"
#include "synth/Note.hpp"
#include "synth/Timbre.hpp"

#include <cstdint>
#include <optional>
#include <vector>

// 一条独立声部：拥有自己的音符序列，可路由到一个或多个通道
// 路由到多个通道并给不同增益即可实现逐通道音量/声像
// 多条 Track 指向不同通道即可实现逐通道独立音高
struct Track {
    std::vector<uint16_t> channels = {};   // 显式路由；非空时优先，可为多通道
    std::vector<float>    gains    = {};   // 与 channels 一一对应；缺省为 1.0
    double pan   = 0.5;                    // 立体声声像 0=左 1=右（channels 为空时生效）
    double width = 1.0;                    // 立体声宽度 0=单声道 1=满宽
    std::vector<ExNote>   notes    = {};   // 顺序旋律（前端）；events 非空时以 events 为准
    std::vector<NoteEvent> events  = {};   // 事件（复音，绝对时间）
    std::optional<Timbre>     timbre   = {};   // 覆盖全局音色；空 = 用 SynthConfig 默认
    std::optional<AdsrConfig> envelope = {};   // 覆盖全局包络（发音方式）；空 = 用全局
    double lowpass   = 0.0;                    // Hz，0 = 关（二阶低通，压低音声部的亮度）
    double highpass  = 0.0;                    // Hz，0 = 关（二阶高通，去掉浑浊的低频）
    double lowpassQ  = 0.707;                  // 二阶低通 Q
    double highpassQ = 0.707;                  // 二阶高通 Q
    double offset    = 0.0;                    // 秒；整轨延迟（strum/让声部错开）
    std::vector<float> sends = {};             // 逐总线效果发送量（与 SynthConfig::bus 一一对应）
};

// 多轨乐曲
struct Song {
    std::vector<Track> tracks = {};
};

// 把单条旋律铺到所有通道
inline Track monoToAll(const std::vector<ExNote>& notes, uint16_t channels, float gain = 1.0f) {
    Track t;
    t.notes = notes;
    for (uint16_t c = 0; c < channels; ++c) {
        t.channels.push_back(c);
        t.gains.push_back(gain);
    }
    return t;
}

inline Song songFromMelody(const std::vector<ExNote>& notes, uint16_t channels = 2) {
    Song s;
    s.tracks.push_back(monoToAll(notes, channels));
    return s;
}
