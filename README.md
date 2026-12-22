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
- `WavWriter`：将 `WavFile` 与 `AudioDataBuffer` 写出为 WAV，也支持写出 IMA ADPCM。
- 采样格式：PCM `U8/S16/S24/S32`、IEEE 浮点 `F32/F64`，以及读取 `WAVE_FORMAT_EXTENSIBLE` 和 IMA ADPCM。
- 其他：`AudioDataBuffer`、采样编解码、`FileStream`/`MemoryStream`、`ByteReader`/`ByteWriter`。

已知限制：可以读取 `Extensible` 格式，但暂不支持写出该扩展块。

## 目录结构

```
include/wav/    WAV 读写核心库
src/main.cpp    命令行入口（读取 WAV 信息）
tests/          测试；tests/data/ 为解析测试用的样例 WAV
```

## 关于 `melody/example` 分支

`melody/example` 分支保留了早期在本项目中尝试的音乐合成器、多轨渲染、乐理/配器笔记以及若干旋律示例。
这部分只是一种借用了LLM实现的娱乐性尝试，主分支不再包含，也不会继续维护该分支。

## END
