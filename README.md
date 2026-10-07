# Wav Processer

> v0.1.0

## 构建与测试

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

默认运行生成 `output.wav`；`./build/WavProcesser <file.wav>` 解析并打印格式信息。

## 目录结构

```
include/wav/     WAV I/O（头文件库）
include/synth/   音符合成
src/main.cpp     命令行入口
melodies/        旋律与多轨示例
tests/           测试；tests/data/ 为解析测试用的样例 WAV
local/           本地忽略资产（不入库）
```

## 合成与多轨模型

- `SynthConfig` / `AdsrConfig`：可配置 ADSR 包络（attack/decay/sustain/release），
  支持 release 随音符时长缩放（`releaseProportional`）；`attackCurve`/`decayCurve`/`releaseCurve`
  控制各段弯曲度：`1` 线性，起音/收音 `>1` 为 **S 曲线**（变化率渐大后渐小），
  衰减 `>1` 为"先慢后快"（更柔不"实"）。乐器差异靠各段时长与 `sustain`（波峰早晚、高能量保持时间）。
- `renderMelody()`：单条旋律渲染到所有通道。
- `Track` / `Song`：`Song` 由多条 `Track` 组成；每条 `Track` 是一个（可复音的）声部，拥有
  音色（`timbre`：Sine/Triangle/Saw/SawSoft/Square/Pulse25/Organ/Bell/Soft 及自定义分音）、
  包络（`envelope`）、二阶滤波（`lowpass`/`highpass` + `Q`）、声像/宽度（`pan`/`width`）与 `offset`。
- 声部内容可用顺序旋律 `notes`（`ExNote`）或**事件** `events`（`NoteEvent`，绝对时间、可任意重叠）。
- 合成用带限波表振荡器（整数比谐波，O(1)）或加性振荡器（非谐／逐分音包络），相位累加、逐帧混音后
  按目标格式（U8/S16/S24/S32/F32/F64）编码。
- 总线处理：`humanize` 抖动、`autoGain` 自动增益、`stereoSpread`（Haas 纵深）、
  高低频搁架 `toneHigh`/`toneLow`、DC 阻断、`bus` 效果链，以及削峰模式
  `clipMode`（`Hard`/`SoftClip`/`Lookahead`）。
- 示例由 `melodies/melodies.hpp` 统一汇总（含《静水》原版、三重奏改编
  `still_water_ensemble`，以及**分谱版** `still_water_orchestral`：钢琴主旋律+伴奏、
  小提琴副旋律/叠奏、大提琴低音）。
- 乐理与配器笔记：`docs/music-theory-and-composition.md`（和声/对位/曲式）与
  `docs/ensemble-orchestration.md`（配器/编曲/合奏）。

### 和弦

用 `Step` 序列表达"单音/和弦"，再由 `songFromSteps()` 展开为多声部、`renderSteps()` 渲染：

```cpp
std::vector<Step> melody = {
    { {Note::C4, 0.5}, {Note::E4, 0.5}, {Note::G4, 0.5} },  // 和弦：多音同时发声
    { Note::D4, 0.5 },                                       // 单音
    { {Note::F4, 0.5}, {Note::A4, 0.5} },                    // 和弦
    { Note::Rest, 1.0 },
};
renderSteps(melody, audioData, cfg);
```

- 由 `songFromSteps()` / `trackFromSteps()` 展开为**一条事件化复音轨**：每步时长 = 该步成员时长的最大值；
  步内成员同起点、按各自时长发声（如"四分 + 十六分"中十六分只响 1/16，不被拉长）。

### 事件化复音（事件轨）

一条 `Track` 可持有 `NoteEvent` 事件列表，按**绝对时间**（秒）描述，允许**任意重叠**
（和弦、连奏、错位长音），无需拆成多条轨：

```cpp
NoteEvent a{Note::C4, 0.0, 1.0};    // 起点 0s，时长 1s
a.timbre = Timbre{Wave::Saw, 10};   // 逐事件音色
a.envelope = AdsrConfig{/* ... */}; // 逐事件包络
a.pan    = 0.25;                    // 逐事件声像
NoteEvent b{Note::E4, 0.0, 1.0};
track.events = {a, b};              // 同一轨内同时发声（复音）
```

- 每个事件拥有独立相位、带限波表与滤波状态；可逐事件覆盖 **音色 / 包络 / 声像 / 增益**。
- `events` 为空时自动由 `notes`（顺序旋律）转换；两者互斥，`events` 优先。
- 顺序旋律与复音事件走同一套渲染路径。

### 音色（`Timbre`）

音色由分音表定义；`wave` 预设（Sine/Triangle/Saw/SawSoft/Square/Pulse25/Organ/Bell/Soft）
或 `custom`（`Partial{ ratio, amp, env? }`）二选一。

- **整数比** → 单周期带限波表（每音色每八度预生成，读取 O(1)）。
- **非整数比 / 逐分音包络 / `spectralDecay`** → 自动改走**加性**合成（逐分音振荡器，
  逐分音 Nyquist 剔除 + 幅度归一化）。
- `unison` / `detuneCents`：齐奏失谐副本，制造厚度。
- `noise` / `noiseColor`：噪声层（`White`/`Pink`/`Brown`）。
- `vibratoHz` / `vibratoCents` / `vibratoDelay`：音高颤音（LFO，延迟后渐入），
  弦乐/人声常用。
- `spectralDecay` / `spectralDecayTime`：谱演化简写，高次随时间更快衰减
  `P_r(t) = exp(-(t/τ0)·(r^d − 1))`（基频 r=1 不受影响）。
- `Partial.env`：逐分音 ADSR，与音符级包络**相乘**（音符级管轮廓，分音级管音色演化）。

```cpp
Timbre bell;                 // 非谐钟声
bell.custom = {{1.0,1.0f},{2.76,0.6f},{5.43,0.3f}};
bell.spectralDecay = 1.5;    // 高次快速衰减
bell.spectralDecayTime = 1.0;

Timbre pad;                  // 齐奏加厚
pad.wave = Wave::Saw; pad.unison = 3; pad.detuneCents = 8.0f;

Timbre piano;                // 轻微非谐 + 亮度衰减（见 still_water_ensemble）
piano.custom = {{1.0,1.0f},{2.0008,0.55f},{3.0054,0.35f}};
```

### 效果（总线 send/return）

- `SynthConfig::bus`：有序效果链（`Effect`，`kind` 为 `Delay`/`Chorus`/`Reverb`）。
- `Track::sends`：与 `bus` 一一对应的发送量；效果为**并联 send/return**，干信号直连主混音。
- 效果尾音会按参数自动延长输出；效果置于限幅之前。

```cpp
Effect rev;  rev.kind = EffectKind::Reverb; rev.reverb.decay = 0.8; rev.reverb.mix = 0.4;
Effect dly;  dly.kind = EffectKind::Delay;  dly.delay.time = 0.3;   dly.delay.pingpong = 1.0;
cfg.bus = { rev, dly };

Track pad;
pad.sends = {0.6f, 0.15f};   // 60% 送混响、15% 送延迟
```

## 已知限制

- 支持读取包含 `Extensible`（`WAVE_FORMAT_EXTENSIBLE`）fmt 块的文件，暂不支持写出该扩展块。

```
WAV 文件格式

4B   "RIFF"      riff文件标记
4B   文件大小    该文件的长度
4B   "WAVE"      wav 文件类型

4B   "fmt "      格式化块标记
4B   16          格式块信息的长度
2B   格式类型    compressionCode     PCM = 1
2B   通道数量    channels
4B   采样率      sampleRate          44'100 / 48'000 Hz
4B   传输率      bytesPerSec         sampleRate * blockAlign
2B   块对齐      blockAlign          channels * bitesPerSample / 8
2B   位深        bitsPerSample       每个采样点的数据大小 PCM U8/S16/S24/S32/F32/F64

36B

// Extensible
2B   实际使用的位数
4B   通道遮罩
16B  GUID
//

4B   "data"      data块
4B   数据段大小                      N * blockAlign

44B + (2 + 4 + 16B)
```



