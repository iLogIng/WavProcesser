#pragma once

#include "synth/Melody.hpp"
#include "synth/Note.hpp"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>

// 一个时间步：单音（notes.size()==1）或和弦（notes.size()>1）。
// 支持 { Note, sec } 表示单音、{ {Note,sec}, {Note,sec}, ... } 表示和弦。
struct Step {
    std::vector<ExNote> notes;

    Step(Note note, double seconds, float gain = 1.0f)
        : notes{ExNote{note, seconds, gain}} {}
    Step(std::initializer_list<ExNote> ns) : notes(ns) {}
};

// 把"单音/和弦"序列展开为**一条事件化复音轨**：
//   每步时长 = 该步成员时长的最大值（步长）；
//   步内每个成员在同一起点发声，按各自时长（不拉长）；Rest 成员不产生事件。
inline Track trackFromSteps(const std::vector<Step>& steps, float gain = 1.0f) {
    Track track;
    double cursor = 0.0;
    for (const auto& s : steps) {
        double stepSeconds = 0.0;
        for (const auto& n : s.notes) stepSeconds = std::max(stepSeconds, std::max(0.0, n.seconds));

        for (const auto& n : s.notes) {
            const double d = std::max(0.0, n.seconds);
            if (n.note == Note::Rest || d <= 0.0) continue;
            NoteEvent e;
            e.note     = n.note;
            e.start    = cursor;
            e.duration = d;
            e.gain     = n.gain * gain;
            track.events.push_back(e);
        }
        cursor += stepSeconds;
    }
    return track;
}

inline Song songFromSteps(const std::vector<Step>& steps,
                          uint16_t channels = 2,
                          float gain = 1.0f) {
    (void)channels;   // 单条事件轨已可复音，通道用默认声像/输出通道
    Song song;
    song.tracks.push_back(trackFromSteps(steps, gain));
    return song;
}
