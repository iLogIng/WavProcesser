#pragma once
#include "synth/Melody.hpp"
#include "synth/Note.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <utility>
#include <vector>

// 《霓虹暮色》(Neon Dusk)
// 抛开功能进行的"学院味"，改用当代和声：静态调式中心 + 加音/延伸和弦。
//
// 手法：
//   * 延伸和弦（9、maj7♯11）、无解决倾向的 sus；
//   * 调式互换（Dmaj9 ↔ Dm9）、半音中音（Dmaj9 ↔ E♭maj9）；
//   * 平行和弦（planing）：Cmaj9 → D♭maj9 → Dmaj9；
//   * 斜杠和弦（F/G）、持续低音（D pedal）；
//   * 固定音型（ostinato）与切分comping；不强求解决。
//
// 结构：32 小节核心（A|B|C|D）循环三遍，约 3'12"：
//   第一遍  铺底 + 稀疏动机
//   第二遍  完整和弦 comping + 主旋律
//   第三遍  高八度、ostinato 叠加、扬后收束
namespace neon_dusk {

inline constexpr double kBar = 2.0;

// 14 个和弦配置（用绝对音名写的 voicing；不含低音）
inline std::vector<Note> voicing(int id) {
    switch (id) {
        case 0:  return {Note::D3,  Note::F4s, Note::A3,  Note::C4s, Note::E4};   // Dmaj9
        case 1:  return {Note::D3,  Note::F4,  Note::A3,  Note::C4,  Note::E4};   // Dm9
        case 2:  return {Note::A2s, Note::D3,  Note::F4,  Note::A3,  Note::E4};   // Bbmaj7♯11
        case 3:  return {Note::G2,  Note::A2s, Note::D3,  Note::F4,  Note::A3};   // Gm9
        case 4:  return {Note::F2,  Note::A2,  Note::C3,  Note::E3,  Note::B3};   // Fmaj7♯11
        case 5:  return {Note::D3s, Note::G3,  Note::A3s, Note::D4,  Note::F4};   // Ebmaj9
        case 6:  return {Note::C3,  Note::E3,  Note::G3,  Note::B3,  Note::D4};   // Cmaj9
        case 7:  return {Note::C3s, Note::F3,  Note::A3s, Note::C4,  Note::D4s};  // Dbmaj9
        case 8:  return {Note::A2,  Note::D3,  Note::E3,  Note::A3,  Note::D4};   // Asus4
        case 9:  return {Note::B2,  Note::D3,  Note::F3s, Note::A3};              // Bm7
        case 10: return {Note::A2s, Note::D3,  Note::F3,  Note::A3};              // Bbmaj7
        case 11: return {Note::F3,  Note::A3,  Note::C4,  Note::E4};              // F/G（斜杠）
        case 12: return {Note::D4,  Note::F4s, Note::A4,  Note::C5s, Note::E5};   // Dmaj9（高）
        case 13: return {Note::D3,  Note::E3,  Note::A3,  Note::D4,  Note::E4};   // Dsus2
    }
    return {Note::D3, Note::F4s, Note::A3};
}

inline Note bassNote(int id) {
    switch (id) {
        case 0:  return Note::D2;
        case 1:  return Note::D2;
        case 2:  return Note::A2s;
        case 3:  return Note::G2;
        case 4:  return Note::F2;
        case 5:  return Note::D2s;
        case 6:  return Note::C3;
        case 7:  return Note::C2s;
        case 8:  return Note::A2;
        case 9:  return Note::B2;
        case 10: return Note::A2s;
        case 11: return Note::G2;
        case 12: return Note::D2;
        case 13: return Note::D2;
    }
    return Note::D2;
}

inline ExNote rest(double seconds) { return ExNote{Note::Rest, seconds, 1.0f}; }

inline std::vector<ExNote> transposed(const std::vector<ExNote>& seq, int semitones) {
    std::vector<ExNote> out;
    out.reserve(seq.size());
    for (const auto& n : seq) {
        ExNote e = n;
        if (n.note != Note::Rest) {
            int v = static_cast<int>(n.note) + semitones;
            v = std::clamp(v, static_cast<int>(kMinNote), static_cast<int>(kMaxNote));
            e.note = static_cast<Note>(v);
        }
        out.push_back(e);
    }
    return out;
}

inline std::vector<ExNote> scaled(std::vector<ExNote> seq, float f) {
    for (auto& n : seq) n.gain *= f;
    return seq;
}

inline void append(std::vector<ExNote>& dst, const std::vector<ExNote>& src) {
    dst.insert(dst.end(), src.begin(), src.end());
}

// 32 小节核心（A|B|C|D）
inline std::vector<int> core() {
    return {
        0, 1, 2, 3,   0, 4, 5, 8,        // A：调式互换 + ♭VI + sus
        6, 7, 0, 9,   10, 11, 5, 8,      // B：平行半音 + 斜杠和弦
        12, 5, 4, 3,  2, 13, 6, 12,      // C：半音中音 + 高把位
        12, 6, 2, 8,  0, 1, 13, 0,       // D：回落
    };
}

inline std::vector<int> fullProgression() {
    std::vector<int> p;
    for (int pass = 0; pass < 3; ++pass) {
        const std::vector<int> c = core();
        p.insert(p.end(), c.begin(), c.end());
    }
    return p;
}

inline float passGain(int bar) {
    if (bar < 32) return 0.80f;
    if (bar < 64) return 1.00f;
    return 1.10f;
}

// 主旋律（8 小节 = 16s，含大跳与切分）
inline std::vector<ExNote> melody() {
    return {
        {Note::A4, 0.75}, {Note::F5s, 0.25}, {Note::E5, 0.5}, {Note::C5s, 0.5},
        {Note::D5, 0.5}, {Note::E5, 0.5}, {Note::F5, 0.5}, {Note::A4, 0.5},
        {Note::F5, 1.0}, {Note::E5, 0.5}, {Note::D5, 0.5},
        {Note::A4s, 0.5}, {Note::A4, 0.5}, {Note::G4, 1.0},
        {Note::F5s, 0.5}, {Note::A5, 0.5}, {Note::F5s, 0.5}, {Note::E5, 0.5},
        {Note::C5, 1.0}, {Note::E5, 0.5}, {Note::B4, 0.5},
        {Note::A4s, 0.5}, {Note::G5, 0.5}, {Note::F5, 1.0},
        {Note::E5, 1.0}, {Note::D5, 1.0},
    };
}

inline std::vector<ExNote> leadLine() {
    std::vector<ExNote> lead;
    // 第一遍：稀疏动机
    lead.push_back(rest(10.0));
    append(lead, {{Note::D5, 0.5}, {Note::F5s, 0.5}, {Note::E5, 0.5}, {Note::C5s, 0.5}});
    lead.push_back(rest(14.0));
    append(lead, {{Note::D5, 0.5}, {Note::F5s, 0.5}, {Note::E5, 0.5}, {Note::C5s, 0.5}});
    lead.push_back(rest(14.0));
    append(lead, {{Note::D5, 0.5}, {Note::F5s, 0.5}, {Note::E5, 0.5}, {Note::C5s, 0.5}});
    lead.push_back(rest(20.0));
    // 第二遍：完整旋律 ×4
    for (int i = 0; i < 4; ++i) append(lead, melody());
    // 第三遍：高八度 ×4
    for (int i = 0; i < 4; ++i) append(lead, transposed(melody(), 12));
    return lead;
}

// 按小节给 lead 施加分段力度
inline void applyPassGain(std::vector<ExNote>& seq, double barSeconds) {
    double t = 0.0;
    for (auto& n : seq) {
        const int bar = static_cast<int>(t / barSeconds);
        n.gain *= passGain(bar);
        t += n.seconds;
    }
}

// comping：五个声部，第一遍铺底长音，第二/三遍切分短和弦
inline std::vector<ExNote> compLine(const std::vector<int>& prog, std::size_t voiceIndex) {
    std::vector<ExNote> out;
    for (std::size_t b = 0; b < prog.size(); ++b) {
        const std::vector<Note> v = voicing(prog[b]);
        const int pass = static_cast<int>(b) / 32;
        if (voiceIndex < v.size()) {
            const Note n = v[voiceIndex];
            if (pass == 0) {
                out.push_back({n, kBar});
            } else {
                out.push_back({n, 0.5}); out.push_back(rest(0.5));
                out.push_back({n, 0.5}); out.push_back(rest(0.5));
            }
        } else {
            out.push_back(rest(kBar));
        }
    }
    return out;
}

// 低音：第一遍持续长音，之后切分
inline std::vector<ExNote> bassLine(const std::vector<int>& prog) {
    std::vector<ExNote> out;
    for (std::size_t b = 0; b < prog.size(); ++b) {
        const Note n = bassNote(prog[b]);
        const int pass = static_cast<int>(b) / 32;
        if (pass == 0) {
            out.push_back({n, kBar});
        } else {
            out.push_back({n, 0.75}); out.push_back(rest(0.25));
            out.push_back({n, 0.5});  out.push_back(rest(0.5));
        }
    }
    return out;
}

// 固定音型（第三遍）：和弦音循环的八分音符
inline std::vector<ExNote> ostinato(const std::vector<int>& prog) {
    static const int order[8] = {0, 2, 1, 3, 4, 3, 2, 1};
    std::vector<ExNote> out;
    for (std::size_t b = 0; b < prog.size(); ++b) {
        if (b < 64) { out.push_back(rest(kBar)); continue; }
        const std::vector<Note> v = voicing(prog[b]);
        for (int k = 0; k < 8; ++k) {
            const std::size_t idx = std::min<std::size_t>(order[k], v.size() - 1);
            out.push_back({v[idx], 0.25});
        }
    }
    return out;
}

inline void route(Track& track, std::initializer_list<uint16_t> ch, std::initializer_list<float> g) {
    track.channels.assign(ch.begin(), ch.end());
    track.gains.assign(g.begin(), g.end());
}

inline Song makeNeonDusk() {
    const std::vector<int> prog = fullProgression();

    std::vector<ExNote> lead = leadLine();
    applyPassGain(lead, kBar);

    std::vector<ExNote> bass = bassLine(prog);
    std::vector<ExNote> ost  = ostinato(prog);

    Song song;

    // 主音：柔和锯齿 + 低通（去掉刺耳的高频边），短促起音
    Timbre leadTimbre; leadTimbre.wave = Wave::SawSoft; leadTimbre.partials = 9;
    AdsrConfig leadEnv; leadEnv.attack = 0.004; leadEnv.release = 0.14;
    Track leadT; leadT.notes = lead; leadT.timbre = leadTimbre;
    leadT.lowpass = 5200.0; leadT.pan = 0.5; leadT.width = 0.5; leadT.envelope = leadEnv;

    // 低音：三角波 + 低通，居中收窄
    Timbre bassTimbre; bassTimbre.wave = Wave::Triangle; bassTimbre.partials = 6;
    Track bassT; bassT.notes = bass; bassT.timbre = bassTimbre;
    bassT.lowpass = 900.0; bassT.pan = 0.5; bassT.width = 0.0;

    // 固定音型：脉冲 + 低通，偏右
    Timbre ostTimbre; ostTimbre.wave = Wave::Pulse25; ostTimbre.partials = 6;
    Track ostT; ostT.notes = ost; ostT.timbre = ostTimbre;
    ostT.lowpass = 6000.0; ostT.pan = 0.62; ostT.width = 0.7;

    song.tracks = {leadT, bassT, ostT};

    // comp：只保留 3 个开放排列的声部（低/中/高），加高通去浑浊
    Timbre compTimbre; compTimbre.wave = Wave::Soft;
    AdsrConfig compEnv; compEnv.attack = 0.010; compEnv.release = 0.10;
    const std::size_t compVoices[3] = {0, 2, 4};
    const double      compPan[3]    = {0.22, 0.50, 0.78};
    for (int k = 0; k < 3; ++k) {
        Track c;
        c.notes    = compLine(prog, compVoices[k]);
        c.timbre   = compTimbre;
        c.highpass = 220.0;    // 低频让给 bass
        c.lowpass  = 3500.0;
        c.pan      = compPan[k];
        c.width    = 0.7;
        c.offset   = 0.004 * static_cast<double>(k);   // strum
        c.envelope = compEnv;
        for (auto& n : c.notes) n.gain *= 0.34f;
        song.tracks.push_back(std::move(c));
    }

    return song;
}

} // namespace neon_dusk

inline const Song kNeonDuskSong = neon_dusk::makeNeonDusk();
