#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// 总线效果（send/return 并联）：各轨按 send 量送入效果输入，
// 效果处理后将湿声叠加回主混音。干信号始终直连主混音。

enum class EffectKind { Delay, Chorus, Reverb };

struct DelayParams {
    double time     = 0.35;    // 秒
    double feedback = 0.35;    // 反馈量 [0,0.98)
    double mix      = 0.25;    // 湿声电平
    double lowpass  = 6000.0;  // 反馈环内低通（Hz）
    double highpass = 120.0;   // 反馈环内高通（Hz）
    double pingpong = 0.0;     // 0=独立，1=左右交叉
};

struct ChorusParams {
    double rate    = 0.5;      // Hz
    double depthMs = 3.0;      // 调制深度（毫秒）
    double mix     = 0.4;
    int    voices  = 2;
};

struct ReverbParams {
    double size      = 0.7;
    double decay     = 0.6;
    double damping   = 0.5;
    double predelayMs = 20.0;
    double mix       = 0.35;
    double width     = 1.0;
};

struct Effect {
    EffectKind kind = EffectKind::Delay;
    DelayParams  delay;
    ChorusParams chorus;
    ReverbParams reverb;
};

namespace synth_effect {

inline constexpr double kPi = 3.14159265358979323846;

inline double onePoleCoeff(double fc, double rate) {
    const double f = std::min(fc, rate * 0.45);
    return f > 0.0 ? 1.0 - std::exp(-2.0 * kPi * f / rate) : 0.0;
}

// 立体声延迟（反馈环内低通/高通 + 可选乒乓）
class Delay {
public:
    void init(double rate, const DelayParams& p) {
        rate_ = rate;
        fb_   = std::clamp(p.feedback, 0.0, 0.98);
        mix_  = p.mix;
        ping_ = std::clamp(p.pingpong, 0.0, 1.0);
        d_    = std::max<std::size_t>(1, static_cast<std::size_t>(p.time * rate));
        cap_  = d_ + static_cast<std::size_t>(0.05 * rate) + 2;
        l_.assign(cap_, 0.0);
        r_.assign(cap_, 0.0);
        idx_  = 0;
        lp_   = onePoleCoeff(p.lowpass, rate);
        hp_   = onePoleCoeff(p.highpass, rate);
        zL_ = zR_ = hL_ = hR_ = 0.0;
    }

    void processFrame(double* x, std::size_t chans) {
        const std::size_t rd = (idx_ + cap_ - d_) % cap_;
        const double dl = l_[rd];
        const double dr = (chans > 1) ? r_[rd] : l_[rd];

        zL_ += lp_ * (dl - zL_); double fL = zL_;
        zR_ += lp_ * (dr - zR_); double fR = zR_;
        hL_ += hp_ * (fL - hL_); fL -= hL_;
        hR_ += hp_ * (fR - hR_); fR -= hR_;

        const double inL = x[0];
        const double inR = (chans > 1) ? x[1] : x[0];
        l_[idx_] = inL + fb_ * ((1.0 - ping_) * fL + ping_ * fR);
        r_[idx_] = inR + fb_ * ((1.0 - ping_) * fR + ping_ * fL);

        x[0] = mix_ * dl;
        if (chans > 1) x[1] = mix_ * dr;

        idx_ = (idx_ + 1) % cap_;
    }

    double tailSeconds() const {
        if (d_ == 0 || fb_ <= 0.0) return 0.0;
        const double repeats = std::log(0.001) / std::log(fb_);
        return (static_cast<double>(d_) / rate_) * std::max(1.0, repeats);
    }

private:
    double rate_ = 44100.0;
    std::vector<double> l_, r_;
    std::size_t idx_ = 0, d_ = 1, cap_ = 1;
    double fb_ = 0.0, mix_ = 0.0, ping_ = 0.0;
    double lp_ = 0.0, hp_ = 0.0;
    double zL_ = 0.0, zR_ = 0.0, hL_ = 0.0, hR_ = 0.0;
};

} // namespace synth_effect

// 单个效果处理器：按 kind 分派到具体 DSP
class EffectProcessor {
public:
    void init(double rate, const Effect& e) {
        kind_ = e.kind;
        if (e.kind == EffectKind::Delay) delay_.init(rate, e.delay);
    }

    void processFrame(double* x, std::size_t chans) {
        switch (kind_) {
            case EffectKind::Delay: delay_.processFrame(x, chans); break;
            case EffectKind::Chorus:
            case EffectKind::Reverb:
            default: break;
        }
    }

    double tailSeconds() const {
        switch (kind_) {
            case EffectKind::Delay: return delay_.tailSeconds();
            default: return 0.0;
        }
    }

private:
    EffectKind kind_ = EffectKind::Delay;
    synth_effect::Delay delay_;
};
