#pragma once
#include "../include/Note.hpp"
#include <vector>

// 《暮色归途》 D 小调五声
// 28 秒，四句结构：叙述 - 展开 - 高潮 - 归落
static const std::vector<ExNote> kDuskReturn = {
    // ── 第一句 · 叙述 ────────────────────────
    {Note::D4,  0.50},
    {Note::F4,  0.50},
    {Note::G4,  1.00},
    {Note::A4,  0.50},
    {Note::G4,  0.50},
    {Note::F4,  1.00},
    {Note::D4,  1.50},
    {Note::C4,  0.50},
    {Note::D4,  1.00},

    // ── 第二句 · 展开 ────────────────────────
    {Note::F4,  0.50},
    {Note::G4,  0.50},
    {Note::A4,  1.00},
    {Note::C5,  0.50},
    {Note::A4,  0.50},
    {Note::G4,  1.00},
    {Note::F4,  0.50},
    {Note::G4,  0.50},
    {Note::A4,  2.00},

    // ── 第三句 · 高潮 ────────────────────────
    {Note::D5,  0.50},
    {Note::C5,  0.50},
    {Note::A4,  1.00},
    {Note::G4,  0.50},
    {Note::A4,  0.50},
    {Note::C5,  1.00},
    {Note::D5,  1.00},
    {Note::F5,  1.00},
    {Note::E5,  0.50},
    {Note::D5,  0.50},

    // ── 第四句 · 归落 ────────────────────────
    {Note::C5,  0.50},
    {Note::A4,  0.50},
    {Note::G4,  1.00},
    {Note::F4,  0.50},
    {Note::G4,  0.50},
    {Note::A4,  1.00},
    {Note::G4,  0.50},
    {Note::F4,  0.50},
    {Note::D4,  2.00},
};
