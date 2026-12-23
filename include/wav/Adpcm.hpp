#pragma once

#include <cstdint>
#include <algorithm>
#include <array>
#include <cmath>

namespace wav::ima
{

// ima 编码格式
// 16bit的 IMA ADPCM 编码产生的数据为一个数组, 数组中每个数都是4个bit(值范围为0x00到0x0F),
// 因为C语言编程中变量的最小单位是byte, 所以通常表示为 uint8_t 数组, 
// 数组中每个元素存储2个 ADPCM 编码值, 或者对于32位系统使用 uint32_t, 每个元素存储8个 ADPCM 编码值.

// 产生的每一个差分数据的编码值都是 4bit数
// 0b . . . .
//    3 2 1 0
// 3: 符号位 表示差值的正负性 0正 1负
// 2: 差值步长下标变化量系数 x1.0
// 1: 差值步长下标变化量系数 x0.5
// 0: 差值步长下标变化量系数 x0.25
//
// 还需要再加上一个固定的 1/8 步长
//
// 如 5(0b0101): *(+1)*(1.25 + 1/8)
// 这一步产生的输出 = 前一步数值 + 当前差值步长 * 1.375
// ()差值步长在差值步长码表中查找)

namespace
{
/* 差值步长码表 */
static const std::array<uint16_t, 89> kStepTable = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};

/* 差值步长下标变化量码表 */
static const std::array<uint8_t, 16> kIndexTable = {
    0xff, 0xff, 0xff, 0xff, 2, 4, 6, 8, // [0, 7]
    0xff, 0xff, 0xff, 0xff, 2, 4, 6, 8, // [0, -7]
};

static uint16_t getStepValue(int index) {
    return kStepTable[index];
}

static int8_t getIndexValue(int code) {
    if (code < 0) {
        return -kIndexTable[std::abs(code)];
    }
    return kIndexTable[code];
}

} // namespace

// 由采样返回编码
// preIndex 存储的是上一次预测的差值步长下标, 通过查表可以得到步长
// preSample 存储的是上一个解码值, 解码还原时产生的就是这个值
uint8_t ADPCM_Encode(int16_t preIndex, int32_t preSample, int32_t curSample, uint16_t& outIndex, int32_t& outCurSample)
{
    // 前向差分
    int32_t forwardDiff = curSample - preSample;
    // 先拿到差值步长
    uint16_t step = getStepValue(preIndex);
    // 首先是固定的 1/8个step *0.125 == /8 == >>3
    int32_t indexBias = (step >> 3);

    // 根据差值, 计算步长的乘数系数
    // (同时产生步长下标的偏移量)

    // 当前输入值, 编码后的输出, 4个bit
    uint8_t code = (forwardDiff < 0) ? 0b1000 : 0b0000;
    forwardDiff = std::abs(forwardDiff);

    // 下面就是按位进行除法, 每一位的结果被依次赋值到code的3,2,1位, 同时presample的值也算出来了

    // x1.0
    if (forwardDiff >= step) {
        code |= 0b0100;
        forwardDiff -= step;
        indexBias += step;
    }
    // x0.5 == /2 == >>1
    step >>= 1;
    if (forwardDiff >= step) {
        code |= 0b0010;
        forwardDiff -= step;
        indexBias += step;
    }
    // x0.25 == /4 == >>2
    step >>= 1;
    if (forwardDiff >= step) {
        code |=0b0001;
        forwardDiff -= step;
        indexBias += step;
    }
    // 如果code值大于等于4或小于等于-4
    // 说明差值大于当前的步长(至少是1 + 1/8 = 1.25倍), 步长要增加, 否则步长要收缩
    // code >= 4  : >= 0b 0 | 100
    // code <= -4 : <= 0b 1 | 100

    // 查表得到下一个数的差值步长下标
    // 避免越界
    int16_t curIndex = preIndex + getIndexValue(code);
    curIndex = std::clamp(curIndex, (int16_t)0, (int16_t)88);

    // 避免越界
    int32_t sample = preSample + ((code & 0b1000) ? -indexBias : indexBias);
    sample = std::clamp(sample, INT16_MIN, INT16_MAX);

    outIndex = curIndex;
    outCurSample = sample;
    return code;
}

// preIndex 上一步预测的差值步长下标
// preSample 上一步的解码值
int16_t ADPCM_Decode(uint8_t code, int16_t preIndex, int32_t preSample, int16_t& outIndex)
{
    uint16_t step=0;
    int32_t forwardDiff=0;

    // 得到当前步长
    step = getStepValue(preIndex);

    // 根据步长和4bit编码值, 计算当前的实际差值
    // 先是1/8的固定差值
    forwardDiff = step>> 3;

    // 第3位, 1倍步长
    if (code&4) {
        forwardDiff += step;
    }
    // 第2位, 0.5倍步长
    if (code&2) {
        forwardDiff += step>>1;
    }
    // 第1位, 0.25倍步长
    if (code&1) {
        forwardDiff += step>>2;
    }

    // 根据正负符号, 加或者减, 算出解码结果
    // 防止越界
    int32_t curSample = preSample + ((code & 0b1000) ? -forwardDiff : forwardDiff);
    curSample = std::clamp(curSample, INT16_MIN, INT16_MAX);

    // 查表, 计算得到下一个差值步长的下标
    // 防止越界
    int16_t curIndex = preIndex + getIndexValue(code);
    curIndex = std::clamp(curIndex, (int16_t)0, (int16_t)88);

    outIndex = curIndex;
    return curSample;
}

} // namespace wav::ima
