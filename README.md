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
- 示例：`melodies/after_the_loop_song.hpp`（主旋律 + 卡农式对位 + 低音，三轨），
  由 `melodies/melodies.hpp` 统一汇总。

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



