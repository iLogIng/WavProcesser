#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

// 音色：用一组谐波（相对基频的比与幅度）定义一个周期的波形，
// 再据此生成带限波表，供振荡器 O(1) 读取。
//
// 说明：单周期波表只能表示"整数比"的谐波（周期波形）；
// 非整数比（真正无谐的钟声）需要多条振荡器或长周期表，这里不支持，
// custom 中的 ratio 请使用整数。
namespace synth_timbre {

inline constexpr double kTwoPi = 6.28318530717958647692;

enum class Wave { Sine, Triangle, Saw, SawSoft, Square, Pulse25, Organ, Bell, Soft };

struct Partial {
    double ratio = 1.0;   // 相对基频（整数）
    float  amp   = 1.0f;
};

struct Timbre {
    Wave wave = Wave::Sine;
    int  partials = 1;               // 谐波上限（含）；仅 wave 预设使用
    std::vector<Partial> custom = {};   // 非空则忽略 wave/partials
};

namespace detail {

inline std::vector<Partial> partialsFor(const Timbre& t) {
    if (!t.custom.empty()) return t.custom;

    std::vector<Partial> p;
    const int n = std::max(1, t.partials);
    switch (t.wave) {
        case Wave::Sine:
            p.push_back({1.0, 1.0f});
            break;
        case Wave::Triangle:
            for (int k = 1; k <= n; k += 2) {
                const float s = (k % 4 == 1) ? 1.0f : -1.0f;
                p.push_back({static_cast<double>(k), s / static_cast<float>(k * k)});
            }
            break;
        case Wave::Saw:
            for (int k = 1; k <= n; ++k) {
                p.push_back({static_cast<double>(k), 1.0f / static_cast<float>(k)});
            }
            break;
        case Wave::SawSoft:   // 更陡滚降，减小刺耳感
            for (int k = 1; k <= n; ++k) {
                p.push_back({static_cast<double>(k),
                             1.0f / static_cast<float>(std::pow(static_cast<double>(k), 1.5))});
            }
            break;
        case Wave::Square:
            for (int k = 1; k <= n; k += 2) {
                p.push_back({static_cast<double>(k), 1.0f / static_cast<float>(k)});
            }
            break;
        case Wave::Pulse25:
            for (int k = 1; k <= n; ++k) {
                const float a = static_cast<float>(std::fabs(std::sin(k * 0.7853981634)) / static_cast<double>(k));
                p.push_back({static_cast<double>(k), a});
            }
            break;
        case Wave::Organ: {
            const int hs[] = {1, 2, 4, 8};
            for (int k : hs) if (k <= n) p.push_back({static_cast<double>(k), 1.0f / static_cast<float>(k)});
            break;
        }
        case Wave::Bell: {
            const int hs[] = {1, 2, 3, 4, 6};
            const float am[] = {1.0f, 0.6f, 0.45f, 0.3f, 0.2f};
            for (int i = 0; i < 5; ++i) if (hs[i] <= n) p.push_back({static_cast<double>(hs[i]), am[i]});
            break;
        }
        case Wave::Soft:
            p.push_back({1.0, 1.0f});
            p.push_back({2.0, 0.3f});
            p.push_back({3.0, 0.12f});
            break;
    }
    return p;
}

} // namespace detail

// 由给定分音生成一个周期的波表（长度 size+1，末元素等于首元素，便于插值）
inline std::vector<float> buildFromPartials(std::vector<Partial> ps, std::size_t size = 4096) {
    if (ps.empty()) ps.push_back({1.0, 1.0f});
    std::vector<float> table(size + 1, 0.0f);

    double maxAbs = 0.0;
    for (std::size_t i = 0; i < size; ++i) {
        const double ph = static_cast<double>(i) / static_cast<double>(size);
        double s = 0.0;
        for (const auto& p : ps) s += static_cast<double>(p.amp) * std::sin(kTwoPi * p.ratio * ph);
        table[i] = static_cast<float>(s);
        maxAbs = std::max(maxAbs, std::fabs(s));
    }
    if (maxAbs > 0.0) {
        const double inv = 1.0 / maxAbs;
        for (std::size_t i = 0; i < size; ++i) table[i] = static_cast<float>(table[i] * inv);
    }
    table[size] = table[0];
    return table;
}

inline std::vector<float> buildWavetable(const Timbre& t, std::size_t size = 4096) {
    return buildFromPartials(detail::partialsFor(t), size);
}

// 带限波表：丢弃高于 maxPartial 的谐波（用于高音区避免 alias）
inline std::vector<float> buildWavetableCapped(const Timbre& t, int maxPartial, std::size_t size = 4096) {
    std::vector<Partial> ps = detail::partialsFor(t);
    const double cap = static_cast<double>(std::max(1, maxPartial)) + 1e-9;
    ps.erase(std::remove_if(ps.begin(), ps.end(),
                            [cap](const Partial& p) { return p.ratio > cap; }),
             ps.end());
    return buildFromPartials(ps, size);
}

// 读取波表：phase ∈ [0,1)
// 用 Catmull-Rom 三次插值，比线性插值更少高音毛刺
inline float wavetableRead(const std::vector<float>& table, double phase) {
    const std::size_t size = table.size() - 1;   // 有效点数（末元素为 guard）
    if (size == 0) return 0.0f;

    double x = phase * static_cast<double>(size);
    if (x < 0.0) x = 0.0;
    const std::size_t i = static_cast<std::size_t>(x) % size;
    const double f = x - std::floor(x);

    const auto at = [&](std::size_t idx) -> double {
        return table[idx % size];
    };
    const double x0 = at(i + size - 1);
    const double x1 = at(i);
    const double x2 = at(i + 1);
    const double x3 = at(i + 2);

    const double a0 = -0.5 * x0 + 1.5 * x1 - 1.5 * x2 + 0.5 * x3;
    const double a1 =        x0 - 2.5 * x1 + 2.0 * x2 - 0.5 * x3;
    const double a2 = -0.5 * x0            + 0.5 * x2;
    const double a3 =        x1;
    return static_cast<float>(((a0 * f + a1) * f + a2) * f + a3);
}

} // namespace synth_timbre

// 允许直接写 Timbre
using synth_timbre::Timbre;
using synth_timbre::Wave;
