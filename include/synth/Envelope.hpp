#pragma once

// 四段包络参数（attack/decay/sustain/release，单位秒；sustain 为电平）
// 各段的弯曲度，1.0=线性：
//   attackCurve  >1 起音更"缓"（拉弦的渐入）
//   decayCurve   >1 达峰后先慢后快（变化率从小到大），更"柔"不"实"
//   releaseCurve >1 收音更缓（渐出）
struct AdsrConfig {
    double attack  = 0.005;
    double decay   = 0.0;
    double sustain = 1.0;
    double release = 0.05;
    double attackCurve  = 1.0;
    double decayCurve   = 1.0;
    double releaseCurve = 1.0;
};
