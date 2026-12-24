# Wav Processer

C++20 header-only 的零依赖 WAV 读写库，用于读取 WAV 信息、解析/编码音频数据以及写出 WAV 文件。

## 构建与测试

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## 使用

读取并打印 WAV 格式信息：

```sh
./build/WavProcesser <file.wav>
```

代码接口位于 `include/wav/`：

- `WavParser`：解析 RIFF/WAVE、`fmt`/`fact`/`data` 等块，读取格式信息并通过 `loadAudio()` 加载音频数据。
- `WavWriter`：从 `AudioDataBuffer` 派生格式并顺序写出 WAV（PCM / IEEE float），也支持写出 IMA ADPCM。
  文件头与各 chunk 大小在写入前一次算好，不依赖 `seekp` 回填；需要显式指定格式时仍可传入 `WavFile`，但会校验它与缓冲区一致。
- `signal::Tone` / `makeToneSequence`：根据频率、幅度、相位和 `AudioFormat` 生成单频正弦 PCM 测试序列。
- 采样格式：PCM `U8/S16/S24/S32`、IEEE 浮点 `F32/F64`，以及读取 `WAVE_FORMAT_EXTENSIBLE` 和 IMA ADPCM。
- 其他：`AudioDataBuffer`、采样编解码、`FileStream`/`MemoryStream`、`ByteReader` 和顺序 `ByteWriter`；
  `SeekableByteWriter` 作为可定位写的可选扩展，供随机读写场景使用。

已知限制：可以读取 `Extensible` 格式，但暂不支持写出该扩展块。

## 目录结构

```
include/wav/
  core/         FourCC、RIFF/WAV 布局、小端字节序工具等基础定义
  audio/        音频采样缓冲区、采样格式与采样编解码
  codec/        ADPCM 编解码
  io/           字节读写接口与文件/内存流
  container/    WAV 文件模型、解析与写出
src/main.cpp    命令行入口（读取 WAV 信息）
tests/          测试；tests/data/ 为解析测试用的样例 WAV
```

## 关于 `melody/example` 分支

`melody/example` 分支保留了早期在本项目中尝试的音乐合成器、多轨渲染、乐理/配器笔记以及若干旋律示例。
这部分只是一种借用了LLM实现的娱乐性尝试，主分支不再包含，也不会继续维护该分支。

## END
