// 覆盖 RTC 通信失败、停振、非法 BCD 和闰日。
#include "rtc_registers.h"
#include <cassert>
#include <cstring>

int main()
{
    uint8_t regs[] = {0x59,0x55,0x23,0x29,0x04,0x02,0x24};
    rtcTimeStruct_t t = {};
    bool ack = true;
    const auto read = [&](uint8_t reg, uint8_t *bytes, size_t n) {
        assert(reg == 4 && n == sizeof(regs));
        memcpy(bytes, regs, n);
        return ack;
    };
    assert(rtc_registers::read_time(read, t) && t.year == 2024 && t.second == 59);
    ack = false;
    assert(!rtc_registers::read_time(read, t) && !t.year);
    ack = true;
    regs[0] |= 0x80;
    assert(!rtc_registers::read_time(read, t));
    regs[0] = 0x1a;
    assert(!rtc_registers::read_time(read, t));
    regs[0] = 0;
    regs[6] = 0x25;
    assert(!rtc_registers::read_time(read, t));
    regs[3] = 0x28;
    assert(rtc_registers::read_time(read, t));
}
