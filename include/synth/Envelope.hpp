#pragma once

// 四段包络参数（attack/decay/sustain/release，单位秒；sustain 为电平）
// attackCurve/releaseCurve：段内的弯曲度，1.0=线性；
//   >1 起音/收音更"缓"（拉弦的渐入渐出），<1 更"陡"（敲击）。
struct AdsrConfig {
    double attack  = 0.005;
    double decay   = 0.0;
    double sustain = 1.0;
    double release = 0.05;
    double attackCurve  = 1.0;
    double releaseCurve = 1.0;
};
