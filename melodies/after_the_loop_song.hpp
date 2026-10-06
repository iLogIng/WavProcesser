#pragma once
#include "after_the_loop.hpp"   // kAfterTheLoop
#include "synth/Melody.hpp"

#include <vector>

namespace dusk_song {

inline Note transpose(Note n, int semitones) {
    if (n == Note::Rest) return Note::Rest;
    const int v = static_cast<int>(n) + semitones;
    if (v < static_cast<int>(kMinNote) || v > static_cast<int>(kMaxNote)) return Note::Rest;
    return static_cast<Note>(v);
}

inline std::vector<ExNote> transposeAll(const std::vector<ExNote>& seq, int semitones) {
    std::vector<ExNote> out;
    out.reserve(seq.size());
    for (const auto& n : seq) {
        ExNote e = n;
        e.note = transpose(n.note, semitones);
        out.push_back(e);
    }
    return out;
}

inline std::vector<ExNote> delayed(const std::vector<ExNote>& seq, double seconds) {
    std::vector<ExNote> out;
    out.reserve(seq.size() + 1);
    out.push_back(ExNote{Note::Rest, seconds, 1.0f});
    out.insert(out.end(), seq.begin(), seq.end());
    return out;
}

} // namespace dusk_song

// 三声部示例：
//   lead    —— 主旋律，同时输出到 ch0/ch1，左右增益略异
//   counter —— 主旋律上方五度、延后半拍的卡农式对位，输出到 ch0
//   bass    —— 主旋律低两个八度，输出到 ch1
inline const Song kAfterTheLoopSong = []{
    Song song;

    Track lead;
    lead.notes    = kAfterTheLoop;
    lead.channels = {0, 1};
    lead.gains    = {1.0f, 0.85f};

    Track counter;
    counter.notes    = dusk_song::delayed(dusk_song::transposeAll(kAfterTheLoop, 7), 0.5);
    counter.channels = {0};
    counter.gains    = {0.55f};

    Track bass;
    bass.notes    = dusk_song::transposeAll(kAfterTheLoop, -24);
    bass.channels = {1};
    bass.gains    = {0.8f};

    song.tracks = {lead, counter, bass};
    return song;
}();
