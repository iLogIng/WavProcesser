#include "synth/NoteSynth.hpp"

#include <cmath>
#include <cstdio>

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

static bool near(double a, double b, double tol) {
    return std::fabs(a - b) <= tol;
}

int main() {
    // 默认：A=0.005, D=0, S=1, R=0.05
    AdsrConfig cfg;
    const double dur = 1.0;
    check(near(envelopeAt(0.0,    dur, cfg), 0.0, 1e-9),  "attack start is 0");
    check(near(envelopeAt(0.0025, dur, cfg), 0.5, 1e-6),  "attack midpoint is 0.5");
    check(near(envelopeAt(0.5,    dur, cfg), 1.0, 1e-9),  "sustain is 1");
    check(near(envelopeAt(0.975,  dur, cfg), 0.5, 1e-6),  "release midpoint is 0.5");
    check(near(envelopeAt(1.0,    dur, cfg), 0.0, 1e-9),  "release end is 0");

    // 完整四段：A=0.01, D=0.1, S=0.5, R=0.1
    AdsrConfig adsr;
    adsr.attack = 0.01;
    adsr.decay = 0.1;
    adsr.sustain = 0.5;
    adsr.release = 0.1;
    check(near(envelopeAt(0.005, dur, adsr), 0.5, 1e-6),  "attack ramp");
    check(near(envelopeAt(0.05,  dur, adsr), 0.8, 1e-6),  "decay ramp");
    check(near(envelopeAt(0.5,   dur, adsr), 0.5, 1e-6),  "sustain plateau");
    check(near(envelopeAt(0.95,  dur, adsr), 0.25, 1e-6), "release ramp");

    // release 随时长缩放
    SynthConfig sc;
    sc.releaseProportional = true;
    sc.releaseRatio = 0.1;
    check(near(sc.envelopeFor(0.25).release, 0.025, 1e-12), "proportional release");

    if (g_failures == 0) {
        std::printf("envelope_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
