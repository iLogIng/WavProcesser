#pragma once

// 四段包络参数（attack/decay/sustain/release，单位秒；sustain 为电平）
struct AdsrConfig {
    double attack  = 0.005;
    double decay   = 0.0;
    double sustain = 1.0;
    double release = 0.05;
};
