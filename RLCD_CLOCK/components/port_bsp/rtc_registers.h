// 校验 PCF85063 单次读取的完整时间寄存器组。
#pragma once

#include <stdint.h>

struct rtcTimeStruct_t {
    int year, month, day, hour, minute, second, week;
};

namespace rtc_registers {
constexpr uint8_t kSeconds = 0x04;

constexpr int decode(uint8_t bcd)
{
    return (bcd & 15) > 9 || (bcd >> 4) > 9 ? -1 : (bcd >> 4) * 10 + (bcd & 15);
}

// Read the oscillator flag and all calendar fields in one transaction.
template<class Read>
bool read_time(Read read, rtcTimeStruct_t &out)
{
    out = {};
    uint8_t b[7] = {};
    if (!read(kSeconds, b, sizeof(b)) || (b[0] & 0x80)) return false;
    const int year = decode(b[6]);
    const rtcTimeStruct_t t = {2000 + year, decode(b[5] & 31), decode(b[3] & 63),
                               decode(b[2] & 63), decode(b[1] & 127), decode(b[0]), b[4] & 7};
    if (year < 0 || t.month < 1 || t.month > 12 || t.day < 1 ||
        t.hour < 0 || t.hour > 23 || t.minute < 0 || t.minute > 59 ||
        t.second < 0 || t.second > 59 || t.week > 6) return false;
    constexpr int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (t.day > days[t.month - 1] + (t.month == 2 && year % 4 == 0)) return false;
    out = t;
    return true;
}
} // namespace rtc_registers
