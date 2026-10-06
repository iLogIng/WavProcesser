#pragma once

#include "synth/Envelope.hpp"
#include "synth/Note.hpp"
#include "synth/Timbre.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

// 事件化音符：以绝对时间（秒）描述一个音，可逐事件覆盖音色/包络/声像/增益。
// 一条 Track 可包含任意重叠的事件（复音）。
struct NoteEvent {
    Note   note     = kMinNote;
    double start    = 0.0;     // 绝对起点（秒）
    double duration = 0.0;     // 时长（秒）
    float  gain     = 1.0f;

    std::optional<Timbre>     timbre   = {};   // 覆盖轨/全局音色
    std::optional<AdsrConfig> envelope = {};   // 覆盖轨/全局包络
    std::optional<double>     pan      = {};   // 覆盖轨声像 0=左 1=右
};

namespace synth_event {

// 顺序旋律 -> 事件（首音在 start，其后依次相接）
inline std::vector<NoteEvent> eventsFromNotes(const std::vector<ExNote>& notes, double start = 0.0) {
    std::vector<NoteEvent> out;
    out.reserve(notes.size());
    double cursor = start;
    for (const auto& n : notes) {
        NoteEvent e;
        e.note     = n.note;
        e.start    = cursor;
        e.duration = n.seconds;
        e.gain     = n.gain;
        out.push_back(e);
        cursor += n.seconds;
    }
    return out;
}

// 按起点稳定排序（同一时刻保持原顺序）
inline std::vector<NoteEvent> sortedByStart(std::vector<NoteEvent> events) {
    std::stable_sort(events.begin(), events.end(),
                     [](const NoteEvent& a, const NoteEvent& b) { return a.start < b.start; });
    return events;
}

} // namespace synth_event
