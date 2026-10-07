#include "synth/Timbre.hpp"

#include <cstdio>

static int g_failures = 0;

static void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("FAIL: %s\n", msg);
        ++g_failures;
    }
}

int main() {
    // 默认正弦 -> 单个波表层，无噪声层
    {
        Timbre t;   // Sine
        const auto layers = resolveLayers(t);
        check(layers.size() == 1, "default resolves to one layer");
        check(layers[0].kind == LayerKind::Wavetable, "integer partials -> wavetable");
        check(layers[0].unison == 1, "unison defaults to 1");
    }

    // 显式整数比 custom -> 波表
    {
        Timbre t;
        t.custom = { {1.0, 1.0f}, {2.0, 0.5f}, {3.0, 0.25f} };
        const auto layers = resolveLayers(t);
        check(layers.size() == 1 && layers[0].kind == LayerKind::Wavetable,
              "integer custom -> wavetable");
    }

    // 非整数比 -> 加性
    {
        Timbre t;
        t.custom = { {1.0, 1.0f}, {2.76, 0.5f} };
        const auto layers = resolveLayers(t);
        check(layers.size() == 1 && layers[0].kind == LayerKind::Additive,
              "non-integer ratio -> additive");
    }

    // 噪声层：附加一层，颜色透传
    {
        Timbre t;
        t.noise = 0.25f;
        t.noiseColor = NoiseColor::Pink;
        const auto layers = resolveLayers(t);
        check(layers.size() == 2, "noise adds a layer");
        check(layers[0].kind == LayerKind::Wavetable, "core layer first");
        check(layers[1].kind == LayerKind::Noise, "second layer is noise");
        check(layers[1].noise == 0.25f && layers[1].noiseColor == NoiseColor::Pink,
              "noise level/color propagated");
    }

    // 失谐/齐奏参数透传到核层
    {
        Timbre t;
        t.detuneCents = 12.0f;
        t.unison = 3;
        const auto layers = resolveLayers(t);
        check(layers[0].detuneCents == 12.0f && layers[0].unison == 3,
              "detune/unison propagated to core layer");
    }

    // unison < 1 被夹到 1
    {
        Timbre t;
        t.unison = 0;
        const auto layers = resolveLayers(t);
        check(layers[0].unison == 1, "unison clamped to >= 1");
    }

    // 逐分音包络使整数比也必须走加性
    {
        Timbre t;
        Partial p2; p2.ratio = 2.0; p2.amp = 0.5f; p2.env = AdsrConfig{};
        t.custom = { {1.0, 1.0f}, p2 };
        const auto layers = resolveLayers(t);
        check(layers[0].kind == LayerKind::Additive, "per-partial env -> additive");
    }

    // spectralDecay 使整数比必须走加性，且参数透传
    {
        Timbre t;
        t.custom = { {1.0, 1.0f}, {2.0, 0.5f} };
        t.spectralDecay = 2.0;
        t.spectralDecayTime = 0.3;
        const auto layers = resolveLayers(t);
        check(layers[0].kind == LayerKind::Additive, "spectralDecay -> additive");
        check(layers[0].spectralDecay == 2.0 && layers[0].spectralDecayTime == 0.3,
              "spectralDecay params propagated");
    }

    if (g_failures == 0) {
        std::printf("timbre_test: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
