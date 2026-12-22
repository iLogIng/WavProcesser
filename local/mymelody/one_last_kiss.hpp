#include "../include/Note.hpp"

#include <array>

namespace {

constexpr double BPM        = 110.0;
constexpr double QUARTER    = 60.0 / BPM;        // 0.54545...
constexpr double EIGHTH     = QUARTER / 2.0;      // 0.27272...
constexpr double SIXTEENTH  = QUARTER / 4.0;      // 0.13636...
constexpr double DOT_EIGHTH = EIGHTH * 1.5;       // 0.40909...
constexpr double HALF       = QUARTER * 2.0;      // 1.0909...
constexpr double WHOLE      = QUARTER * 4.0;      // 2.1818...

}

constexpr std::array<ExNote, 108> kOneLastKiss = {{
    // 第 4 小节后半：6 3 53 5
    {Note::G5s, SIXTEENTH}, {Note::D5s, SIXTEENTH},
    {Note::F5s, SIXTEENTH}, {Note::D5s, SIXTEENTH}, {Note::F5s, EIGHTH},

    // 第 5 小节：3 - - -
    {Note::D5s, WHOLE},

    // 第 6 小节：6 6 6 6 6 6 6 6
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},

    // 第 7 小节：7 7 7 7 7 7 7 7
    {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH},
    {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH},

    // 第 8 小节：7 7 7 7 7 7 7 7
    {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH},
    {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH}, {Note::A5s, SIXTEENTH},

    // 第 9 小节：7 5 3 2 - 0 0  → 保留中间的休止，但开头无休止
    {Note::A5s, SIXTEENTH}, {Note::F5s, SIXTEENTH},
    {Note::D5s, SIXTEENTH}, {Note::C5s, SIXTEENTH},
    {Note::C5s, QUARTER},
    {Note::Rest, QUARTER}, {Note::Rest, QUARTER},

    // 第 10 小节：6666 63 232. 0
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},
    {Note::G5s, SIXTEENTH}, {Note::D5s, SIXTEENTH},
    {Note::C5s, SIXTEENTH}, {Note::D5s, SIXTEENTH},
    {Note::C5s, DOT_EIGHTH},
    {Note::Rest, QUARTER},

    // 第 11 小节：6 66 623 32 0 1
    {Note::G5s, EIGHTH},
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},
    {Note::C5s, SIXTEENTH}, {Note::D5s, SIXTEENTH},
    {Note::D5s, SIXTEENTH}, {Note::C5s, SIXTEENTH},
    {Note::Rest, QUARTER},
    {Note::B4, EIGHTH},

    // 第 12 小节：6666 6332 32. 0 1
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},
    {Note::G5s, SIXTEENTH}, {Note::D5s, SIXTEENTH},
    {Note::D5s, SIXTEENTH}, {Note::C5s, SIXTEENTH},
    {Note::D5s, DOT_EIGHTH},
    {Note::Rest, QUARTER},
    {Note::B4, EIGHTH},

    // 第 13 小节：6 66 63 2 32. 2
    {Note::G5s, EIGHTH},
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},
    {Note::D5s, SIXTEENTH}, {Note::C5s, SIXTEENTH},
    {Note::D5s, DOT_EIGHTH},
    {Note::C5s, EIGHTH},

    // 第 14 小节：6666 6332 32. 0 11
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},
    {Note::G5s, SIXTEENTH}, {Note::D5s, SIXTEENTH},
    {Note::D5s, SIXTEENTH}, {Note::C5s, SIXTEENTH},
    {Note::D5s, DOT_EIGHTH},
    {Note::Rest, QUARTER},
    {Note::B4, EIGHTH}, {Note::B4, EIGHTH},

    // 第 15 小节：6666 6332 32 0 1
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},
    {Note::G5s, SIXTEENTH}, {Note::D5s, SIXTEENTH},
    {Note::D5s, SIXTEENTH}, {Note::C5s, SIXTEENTH},
    {Note::D5s, EIGHTH},
    {Note::Rest, QUARTER},
    {Note::B4, QUARTER},

    // 第 16 小节：6666 6332 32. （删去最后的四分休止）
    {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH}, {Note::G5s, SIXTEENTH},
    {Note::G5s, SIXTEENTH}, {Note::D5s, SIXTEENTH},
    {Note::D5s, SIXTEENTH}, {Note::C5s, SIXTEENTH},
    {Note::D5s, DOT_EIGHTH},
}};


