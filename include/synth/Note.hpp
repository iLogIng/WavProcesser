#pragma once
#include <cstdint>
#include <cmath>
#include <array>

enum class Note : uint8_t {
    // 八度 -1
    C_1  = 0, C_1s = 1, D_1  =  2, D_1s =  3,
    E_1  = 4, F_1  = 5, F_1s =  6, G_1  =  7,
    G_1s = 8, A_1  = 9, A_1s = 10, B_1  = 11,

    // 八度 0
    C0  = 12, C0s = 13, D0  = 14, D0s = 15,
    E0  = 16, F0  = 17, F0s = 18, G0  = 19,
    G0s = 20, A0  = 21, A0s = 22, B0  = 23,

    // 八度 1
    C1  = 24, C1s = 25, D1  = 26, D1s = 27,
    E1  = 28, F1  = 29, F1s = 30, G1  = 31,
    G1s = 32, A1  = 33, A1s = 34, B1  = 35,

    // 八度 2
    C2  = 36, C2s = 37, D2  = 38, D2s = 39,
    E2  = 40, F2  = 41, F2s = 42, G2  = 43,
    G2s = 44, A2  = 45, A2s = 46, B2  = 47,

    // 八度 3
    C3  = 48, C3s = 49, D3  = 50, D3s = 51,
    E3  = 52, F3  = 53, F3s = 54, G3  = 55,
    G3s = 56, A3  = 57, A3s = 58, B3  = 59,

    // 八度 4（中央 C 所在八度）
    C4  = 60, C4s = 61, D4  = 62, D4s = 63,
    E4  = 64, F4  = 65, F4s = 66, G4  = 67,
    G4s = 68, A4  = 69, A4s = 70, B4  = 71,

    // 八度 5
    C5  = 72, C5s = 73, D5  = 74, D5s = 75,
    E5  = 76, F5  = 77, F5s = 78, G5  = 79,
    G5s = 80, A5  = 81, A5s = 82, B5  = 83,

    // 八度 6
    C6  = 84, C6s = 85, D6  = 86, D6s = 87,
    E6  = 88, F6  = 89, F6s = 90, G6  = 91,
    G6s = 92, A6  = 93, A6s = 94, B6  = 95,

    // 八度 7
    C7  = 96, C7s = 97, D7  = 98, D7s = 99,
    E7  = 100, F7 = 101, F7s = 102, G7 = 103,
    G7s = 104, A7 = 105, A7s = 106, B7 = 107,

    // 八度 8
    C8  = 108, C8s = 109, D8  = 110, D8s = 111,
    E8  = 112, F8  = 113, F8s = 114, G8  = 115,
    G8s = 116, A8  = 117, A8s = 118, B8  = 119,

    Rest = 255,
};

constexpr Note kMinNote = Note::C_1;
constexpr Note kMaxNote = Note::B8;
constexpr size_t kNoteCount = static_cast<size_t>(kMaxNote) - static_cast<size_t>(kMinNote) + 1;

struct ExNote
{
    Note    note    = kMinNote;
    double  seconds = 0.0;
    float   gain    = 1.0f;   // 音符力度，默认 1
};

static inline
const std::array<double, kNoteCount>& make_frequency_table() {
    static const std::array<double, kNoteCount> table = []{
        std::array<double, kNoteCount> t{};
        for (size_t i = 0; i < kNoteCount; ++i) {
            t[i] = 440.0 * std::pow(2.0, (static_cast<double>(i) - 69.0) / 12.0);
        }
        return t;
    }();
    return table;
}

static inline
double note_frequency(Note n) {
    return 440.0 * std::pow(2.0, (static_cast<int>(n) - 69) / 12.0);
}

static inline
double note_frequency_fast(Note n) {
    if (n == Note::Rest) return 0.0;
    const size_t idx = static_cast<size_t>(n);
    if (idx >= kNoteCount) return 0.0;
    return make_frequency_table()[idx];
}



