#pragma once

// 四段包络参数（attack/decay/sustain/release，单位秒；sustain 为电平）
// 各段的弯曲度，1.0=线性：
//   attackCurve  >1 起音为 S 曲线（变化率渐大后渐小，缓入）
//   decayCurve   >1 达峰后先慢后快（变化率从小到大），更"柔"不"实"
//   releaseCurve >1 收音为 S 曲线（缓出，早期速率慢）
// 乐器差异体现在各段时长与 sustain（波峰早晚、高能量保持时间）。
struct AdsrConfig {
    double attack  = 0.005;
    double decay   = 0.0;
    double sustain = 1.0;
    double release = 0.05;
    double attackCurve  = 1.0;
    double decayCurve   = 1.0;
    double releaseCurve = 1.0;
};
