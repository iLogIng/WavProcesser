# Wav Processer

> v0.1.0  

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
``````



