#pragma once
#include <stdint.h>
#include <stdio.h>

// Countdown timer and stopwatch, free of Arduino calls for host tests. Both
// run on the millisecond counter, so setting the clock does not disturb them.
namespace timermodel {
constexpr int minMinutes=1, maxMinutes=99;

struct Countdown {
    bool running=false;
    uint32_t endsAt=0;
    void start(uint32_t now,int minutes) {
        running=true;
        endsAt=now+uint32_t(minutes)*60000u;
    }
    void cancel() { running=false; }
    // Whole seconds left, rounded up, so that it shows 05:00 at the start
    // and reaches 00:00 as it rings.
    uint32_t remaining(uint32_t now) const {
        const int32_t left=int32_t(endsAt-now);
        return running && left>0 ? (uint32_t(left)+999u)/1000u : 0;
    }
    // True once, when the time is up.
    bool finished(uint32_t now) {
        if(!running || int32_t(endsAt-now)>0) return false;
        running=false;
        return true;
    }
};

// One tap starts it, the next stops it with the time left showing, and a
// third clears it.
struct Stopwatch {
    enum State : uint8_t { Idle, Running, Stopped };
    State state=Idle;
    uint32_t began=0, total=0;
    void tap(uint32_t now) {
        if(state==Idle) {
            state=Running;
            began=now;
        } else if(state==Running) {
            state=Stopped;
            total=now-began;
        } else state=Idle;
    }
    uint32_t elapsed(uint32_t now) const {
        return state==Running ? (now-began)/1000u : state==Stopped ? total/1000u : 0;
    }
};

// 04:59 below an hour, 1:04:59 from there on. Digits and colons only: the
// clock face draws it with the header numerals.
inline void format(uint32_t seconds,char *out,size_t size) {
    if(seconds>359999u) seconds=359999u; // 99:59:59
    if(seconds<3600u) snprintf(out,size,"%02u:%02u",unsigned(seconds/60u),unsigned(seconds%60u));
    else snprintf(out,size,"%u:%02u:%02u",unsigned(seconds/3600u),unsigned(seconds/60u%60u),unsigned(seconds%60u));
}
}
