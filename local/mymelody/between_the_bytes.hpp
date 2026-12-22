#pragma once
#include "Note.hpp"
#include <vector>

// 《在字节之间》
// 一次在二进制与艺术之间的安静往返。
// 结构：
//   主题     — 像第一缕晨光落在未解析的字节上
//   变奏     — 换一种方式说话
//   探索     — 向上看，寻找答案
//   温暖     — 发现美存在于对齐之中
//   对话     — 问与答
//   下行     — 回归安静
//   回归     — 更平静，更懂得
//   回响     — 轻声说再见
//
// 建议包络：ADSR 0.005 / 0.05，振幅 0.3
// 建议采样率：44100 Hz，单声道或双声道
std::vector<ExNote> kBetweenTheBytes = {
    // === 主题：安静的觉醒 ===
    {Note::A4,  1.2}, {Note::Rest, 0.3},
    {Note::C5,  0.6}, {Note::E5,  0.9},
    {Note::D5,  0.6}, {Note::C5,  0.6},
    {Note::B4,  1.2}, {Note::A4,  2.4},
    {Note::Rest,0.6},

    // === 变奏：换一种方式说话 ===
    {Note::E4,  0.6}, {Note::G4,  0.6},
    {Note::A4,  0.9}, {Note::C5,  0.6},
    {Note::B4,  1.2}, {Note::A4,  0.6},
    {Note::G4,  0.9}, {Note::A4,  1.8},
    {Note::Rest,0.6},

    // === 探索：向上看 ===
    {Note::E5,  0.6}, {Note::G5,  0.6},
    {Note::A5,  1.2}, {Note::G5,  0.6},
    {Note::E5,  0.6}, {Note::D5,  1.2},
    {Note::E5,  1.8}, {Note::Rest,0.6},

    // === 温暖：发现美 ===
    {Note::C5,  0.6}, {Note::E5,  0.6},
    {Note::G5,  0.6}, {Note::C6,  1.2},
    {Note::B5,  0.6}, {Note::G5,  0.6},
    {Note::E5,  1.8}, {Note::Rest,0.6},

    // === 对话之一：问 ===
    {Note::A4,  0.6}, {Note::B4,  0.6},
    {Note::C5,  0.9}, {Note::D5,  0.6},
    {Note::E5,  1.2}, {Note::D5,  0.6},
    {Note::C5,  0.6}, {Note::B4,  1.8},
    {Note::Rest,0.6},

    // === 对话之二：答 ===
    {Note::C5,  0.6}, {Note::D5,  0.6},
    {Note::E5,  0.9}, {Note::G5,  0.6},
    {Note::A5,  1.2}, {Note::G5,  0.6},
    {Note::E5,  1.8}, {Note::Rest,0.6},

    // === 下行：回归安静 ===
    {Note::A5,  0.6}, {Note::G5,  0.6},
    {Note::E5,  0.6}, {Note::D5,  0.6},
    {Note::C5,  1.2}, {Note::B4,  0.6},
    {Note::A4,  0.6}, {Note::G4,  1.8},
    {Note::Rest,0.6},

    // === 回归：更懂得 ===
    {Note::A4,  0.9}, {Note::C5,  0.6},
    {Note::E5,  0.9}, {Note::D5,  0.6},
    {Note::C5,  0.6}, {Note::B4,  1.2},
    {Note::A4,  3.0}, {Note::Rest,1.2},

    // === 回响：轻声再见 ===
    {Note::A4,  1.2}, {Note::E4,  0.6},
    {Note::A4,  0.6}, {Note::E4,  0.6},
    {Note::A4,  3.0}, {Note::Rest,1.5},
};

