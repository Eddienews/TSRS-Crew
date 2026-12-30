#pragma once
#include <stdint.h>
#include "TimeModel.hpp"

// DS3231 time registers, free of Arduino calls for host tests. The chip
// keeps UTC, in 24-hour form.
namespace rtcmodel {
constexpr uint8_t address=0x68, timeRegister=0x00, controlRegister=0x0e, statusRegister=0x0f;
constexpr uint8_t stopped=0x80; // Status: the oscillator has stopped since the time was written.
constexpr uint8_t halted=0x80;  // Control: the oscillator does not run on battery.

inline uint8_t bcd(int value) { return uint8_t(value/10*16+value%10); }
inline int plain(uint8_t value) { return (value>>4)>9 || (value&15)>9 ? -1 : (value>>4)*10+(value&15); }

inline void encode(const timemodel::Wall &w,uint8_t out[7]) {
    const int64_t days=timemodel::flat(w)/86400;
    out[0]=bcd(w.second);
    out[1]=bcd(w.minute);
    out[2]=bcd(w.hour);
    out[3]=uint8_t((days+4)%7+1); // 1 is Sunday. The clock does not use it.
    out[4]=bcd(w.day);
    out[5]=bcd(w.month);
    out[6]=bcd(w.year%100);
}

// False for anything that is not a real moment this firmware can show,
// such as the year 2000 of a chip that was never set.
inline bool decode(const uint8_t in[7],timemodel::Wall &w) {
    int hour;
    if(in[2]&0x40) { // Written by something else in 12-hour form.
        hour=plain(in[2]&0x1f);
        if(hour<1 || hour>12) return false;
        hour=hour%12+(in[2]&0x20 ? 12 : 0);
    } else hour=plain(in[2]&0x3f);
    w.second=plain(in[0]&0x7f);
    w.minute=plain(in[1]&0x7f);
    w.hour=hour;
    w.day=plain(in[4]&0x3f);
    w.month=plain(in[5]&0x1f);
    w.year=2000+plain(in[6]);
    return plain(in[6])>=0 && timemodel::valid(w);
}

// Local time minus UTC as a POSIX TZ value, whose sign runs the other way.
// Used until the network names the real zone.
inline void zoneText(long offset,char *out,size_t size) {
    const long a=offset<0 ? -offset : offset;
    snprintf(out,size,"LCL%c%ld:%02ld:%02ld",offset>0 ? '-' : '+',a/3600,a%3600/60,a%60);
}
inline bool offsetOk(long offset) { return offset>=-14*3600 && offset<=14*3600; }
}
