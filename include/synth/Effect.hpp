#pragma once

#include <algorithm>
#include <array>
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

// 合唱：多声部调制延迟（线性插值），产生厚度与去相关
class Chorus {
public:
    void init(double rate, const ChorusParams& p) {
        rate_   = rate;
        mix_    = p.mix;
        voices_ = std::max(1, p.voices);
        depth_  = std::max(0.0, p.depthMs) * 0.001 * rate;
        base_   = 0.010 * rate;
        cap_    = static_cast<std::size_t>(base_ + depth_) + static_cast<std::size_t>(0.01 * rate) + 2;
        l_.assign(cap_, 0.0);
        r_.assign(cap_, 0.0);
        idx_    = 0;
        phase_  = 0.0;
        inc_    = std::max(0.0, p.rate) / rate;
    }

    void processFrame(double* x, std::size_t chans) {
        l_[idx_] = x[0];
        r_[idx_] = (chans > 1) ? x[1] : x[0];

        double wl = 0.0, wr = 0.0;
        for (int v = 0; v < voices_; ++v) {
            const double ph = phase_ + static_cast<double>(v) / voices_;
            const double m  = 0.5 * (1.0 + std::sin(2.0 * kPi * ph));
            const double del = base_ + depth_ * m;
            double rp = static_cast<double>(idx_) - del;
            while (rp < 0.0) rp += static_cast<double>(cap_);
            const std::size_t i0 = static_cast<std::size_t>(rp);
            const double fr = rp - static_cast<double>(i0);
            const std::size_t i1 = (i0 + 1) % cap_;
            wl += l_[i0] * (1.0 - fr) + l_[i1] * fr;

            // 右声道 LFO 相位偏移，制造立体声去相关
            const double mR = 0.5 * (1.0 + std::sin(2.0 * kPi * (ph + 0.25)));
            const double delR = base_ + depth_ * mR;
            double rpR = static_cast<double>(idx_) - delR;
            while (rpR < 0.0) rpR += static_cast<double>(cap_);
            const std::size_t j0 = static_cast<std::size_t>(rpR);
            const double frR = rpR - static_cast<double>(j0);
            const std::size_t j1 = (j0 + 1) % cap_;
            wr += r_[j0] * (1.0 - frR) + r_[j1] * frR;
        }
        wl /= voices_;
        wr /= voices_;
        x[0] = mix_ * wl;
        if (chans > 1) x[1] = mix_ * wr;

        phase_ += inc_;
        phase_ -= std::floor(phase_);
        idx_ = (idx_ + 1) % cap_;
    }

    double tailSeconds() const { return (base_ + depth_) / rate_ + 0.02; }

private:
    double rate_ = 44100.0;
    std::vector<double> l_, r_;
    std::size_t idx_ = 0, cap_ = 1;
    double base_ = 0.0, depth_ = 0.0, mix_ = 0.0, phase_ = 0.0, inc_ = 0.0;
    int voices_ = 2;
};

// 低通反馈梳状滤波器（Freeverb 风格）
class Comb {
public:
    void init(std::size_t n, double feedback, double damp) {
        buf_.assign(std::max<std::size_t>(1, n), 0.0);
        idx_ = 0; store_ = 0.0;
        fb_ = feedback; d1_ = damp; d2_ = 1.0 - damp;
    }
    double process(double in) {
        const double out = buf_[idx_];
        store_ = out * d2_ + store_ * d1_;
        buf_[idx_] = in + store_ * fb_;
        idx_ = (idx_ + 1) % buf_.size();
        return out;
    }
private:
    std::vector<double> buf_; std::size_t idx_ = 0;
    double store_ = 0.0, fb_ = 0.0, d1_ = 0.0, d2_ = 1.0;
};

class Allpass {
public:
    void init(std::size_t n, double feedback = 0.5) {
        buf_.assign(std::max<std::size_t>(1, n), 0.0);
        idx_ = 0; fb_ = feedback;
    }
    double process(double in) {
        const double bufout = buf_[idx_];
        const double out = -in + bufout;
        buf_[idx_] = in + bufout * fb_;
        idx_ = (idx_ + 1) % buf_.size();
        return out;
    }
private:
    std::vector<double> buf_; std::size_t idx_ = 0; double fb_ = 0.5;
};

// Freeverb：8 梳状 + 4 全通，左右声道带立体声扩展
class Reverb {
public:
    void init(double rate, const ReverbParams& p) {
        rate_  = rate;
        scale_ = rate / 44100.0;
        mix_   = p.mix;
        width_ = std::clamp(p.width, 0.0, 1.0);

        const int combT[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
        const int apT[4]   = {556, 441, 341, 225};

        combScale_ = 0.7 + 0.6 * std::clamp(p.size, 0.0, 1.0);
        fb_        = std::clamp(0.70 + 0.28 * std::clamp(p.decay, 0.0, 1.0), 0.0, 0.98);
        const double damp = std::clamp(p.damping, 0.0, 1.0);

        for (int i = 0; i < 8; ++i) {
            combL_[i].init(static_cast<std::size_t>(combT[i] * scale_ * combScale_), fb_, damp);
            combR_[i].init(static_cast<std::size_t>((combT[i] + 23) * scale_ * combScale_), fb_, damp);
        }
        for (int i = 0; i < 4; ++i) {
            apL_[i].init(static_cast<std::size_t>(apT[i] * scale_));
            apR_[i].init(static_cast<std::size_t>((apT[i] + 23) * scale_));
        }

        preSamples_ = static_cast<std::size_t>(std::max(0.0, p.predelayMs) * 0.001 * rate);
        preCap_     = preSamples_ + 2;
        preL_.assign(preCap_, 0.0);
        preR_.assign(preCap_, 0.0);
        preIdx_ = 0;
    }

    void processFrame(double* x, std::size_t chans) {
        const double inL = x[0];
        const double inR = (chans > 1) ? x[1] : x[0];

        double pL = inL, pR = inR;
        if (preSamples_ > 0) {
            const std::size_t rd = (preIdx_ + preCap_ - preSamples_) % preCap_;
            pL = preL_[rd]; pR = preR_[rd];
            preL_[preIdx_] = inL; preR_[preIdx_] = inR;
            preIdx_ = (preIdx_ + 1) % preCap_;
        }

        double yL = 0.0, yR = 0.0;
        for (int i = 0; i < 8; ++i) { yL += combL_[i].process(pL); yR += combR_[i].process(pR); }
        for (int i = 0; i < 4; ++i) { yL = apL_[i].process(yL); yR = apR_[i].process(yR); }

        const double wet1 = mix_ * (width_ * 0.5 + 0.5);
        const double wet2 = mix_ * ((1.0 - width_) * 0.5);
        x[0] = wet1 * yL + wet2 * yR;
        if (chans > 1) x[1] = wet1 * yR + wet2 * yL;
    }

    double tailSeconds() const {
        const double pred = static_cast<double>(preSamples_) / rate_;
        if (fb_ <= 0.0) return pred;
        const double maxLen = (1617.0 + 23.0) * scale_ * combScale_;
        return pred + (maxLen / rate_) * std::log(0.001) / std::log(fb_);
    }

private:
    double rate_ = 44100.0, scale_ = 1.0, combScale_ = 1.0;
    double fb_ = 0.0, mix_ = 0.0, width_ = 1.0;
    std::array<Comb, 8>    combL_, combR_;
    std::array<Allpass, 4> apL_, apR_;
    std::vector<double> preL_, preR_;
    std::size_t preIdx_ = 0, preSamples_ = 0, preCap_ = 2;
};

} // namespace synth_effect

// 单个效果处理器：按 kind 分派到具体 DSP
class EffectProcessor {
public:
    void init(double rate, const Effect& e) {
        kind_ = e.kind;
        if (e.kind == EffectKind::Delay)       delay_.init(rate, e.delay);
        else if (e.kind == EffectKind::Chorus) chorus_.init(rate, e.chorus);
        else if (e.kind == EffectKind::Reverb) reverb_.init(rate, e.reverb);
    }

    void processFrame(double* x, std::size_t chans) {
        switch (kind_) {
            case EffectKind::Delay:  delay_.processFrame(x, chans); break;
            case EffectKind::Chorus: chorus_.processFrame(x, chans); break;
            case EffectKind::Reverb: reverb_.processFrame(x, chans); break;
            default: break;
        }
    }

    double tailSeconds() const {
        switch (kind_) {
            case EffectKind::Delay:  return delay_.tailSeconds();
            case EffectKind::Chorus: return chorus_.tailSeconds();
            case EffectKind::Reverb: return reverb_.tailSeconds();
            default: return 0.0;
        }
    }

private:
    EffectKind kind_ = EffectKind::Delay;
    synth_effect::Delay  delay_;
    synth_effect::Chorus chorus_;
    synth_effect::Reverb reverb_;
};
