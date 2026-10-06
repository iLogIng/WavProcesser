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

// 把"单音/和弦"序列展开为多声部 Song：
//   声部数 = 各步成员数的最大值；
//   每步时长 = 该步成员时长的最大值；
//   第 v 声部按成员自身时长发声，剩余时间补 Rest，缺成员则整步为 Rest。
inline Song songFromSteps(const std::vector<Step>& steps,
                          uint16_t channels = 2,
                          float gain = 1.0f) {
    std::size_t voices = 0;
    for (const auto& s : steps) voices = std::max(voices, s.notes.size());

    Song song;
    song.tracks.reserve(voices);

    for (std::size_t v = 0; v < voices; ++v) {
        Track track;
        for (const auto& s : steps) {
            double stepSeconds = 0.0;
            for (const auto& n : s.notes) {
                stepSeconds = std::max(stepSeconds, std::max(0.0, n.seconds));
            }

            if (v < s.notes.size()) {
                ExNote note = s.notes[v];
                note.seconds = std::max(0.0, note.seconds);
                const double sounding = note.seconds;
                track.notes.push_back(note);
                if (stepSeconds > sounding) {
                    track.notes.push_back(ExNote{Note::Rest, stepSeconds - sounding, 1.0f});
                }
            } else if (stepSeconds > 0.0) {
                track.notes.push_back(ExNote{Note::Rest, stepSeconds, 1.0f});
            }
        }

        if (track.notes.empty()) continue;

        for (uint16_t c = 0; c < channels; ++c) {
            track.channels.push_back(c);
            track.gains.push_back(gain);
        }
        song.tracks.push_back(std::move(track));
    }
    return song;
}
