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
  支持 release 随音符时长缩放（`releaseProportional`）。
- `renderMelody()`：单条旋律渲染到所有通道。
- `Track` / `Song`：多轨模型。一条 `Track` 拥有独立音符序列，可路由到一个或多个通道：
  - 多条 `Track` 指向不同通道 → **逐通道独立音高**；
  - 一条 `Track` 扇出到多个通道并给不同 `gains` → **逐通道音量/声像**。
- 合成采用相位累加器，逐帧混音后按目标格式（U8/S16/S24/S32/F32/F64）编码写入。
- 混音后默认走软限幅（`SynthConfig::softClip`，`tanh` 曲线），缓解多轨叠加的削波；关闭则退回硬限幅。
- 示例：`melodies/after_the_loop_song.hpp`（主旋律 + 卡农式对位 + 低音，三轨），
  由 `melodies/melodies.hpp` 统一汇总。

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

- 声部数 = 各步成员数的最大值；每步时长 = 该步成员时长的最大值。
- 步内成员按各自时长发声，剩余时间补 `Rest`：如"四分 + 十六分"中十六分只响 1/16，不会被拉长。
- 需要"同一轨内任意重叠、步内不同时长"等更复杂复音时，见下方后续方向。

### 后续方向：事件化轨道

当前 `Track` 是"顺序音符"，同一轨内音符互不重叠，和弦靠多条轨展开。后续可将 `Track` 改为
"带起始时间与时长的事件集合"，渲染时按时间轴收集活动音符——即可在同一轨内表达任意重叠
（真正的复音、交叉淡化、步内不同时长等）。此为方向记录，尚未实现。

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



