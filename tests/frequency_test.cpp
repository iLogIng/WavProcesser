#include "synth/Note.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

int main() {
    // 快查表与精确公式在整个音域内一致（修复 size_t 下溢后）
    for (int i = static_cast<int>(kMinNote); i <= static_cast<int>(kMaxNote); ++i) {
        const Note n = static_cast<Note>(i);
        const double fast = note_frequency_fast(n);
        const double slow = note_frequency(n);
        if (std::fabs(fast - slow) > 1e-9 * std::max(1.0, slow)) {
            std::printf("FAIL: note %d fast=%.6f slow=%.6f\n", i, fast, slow);
            ++g_failures;
        }
    }

    check(std::fabs(note_frequency_fast(Note::A4) - 440.0) < 1e-9, "A4 == 440");
    check(std::fabs(note_frequency_fast(Note::D4) - 293.6648) < 1e-3, "D4 ~ 293.665");
    check(std::fabs(note_frequency_fast(Note::C4) - 261.6256) < 1e-3, "C4 ~ 261.626");
    check(note_frequency_fast(Note::Rest) == 0.0, "Rest is silent");

    if (g_failures == 0) {
        std::printf("frequency_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
