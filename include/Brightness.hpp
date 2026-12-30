#pragma once
#include <stdint.h>

// Day and night backlight from the CYD light sensor. Kept free of Arduino
// calls so the behaviour can be checked by the host tests.
//
// The sensor only resolves near darkness: measured on a dual-USB CYD it sits
// at the ADC floor in any lit room and rises by well under 100 mV when
// covered. That supports two levels, not a continuous curve.
namespace brightness {
constexpr int full=4095;

struct Limits {
    int nightMv;      // At or above this the room counts as dark.
    int dayMv;        // At or below this the room counts as lit.
    uint32_t dwellMs; // A change must hold this long. Ignores passing shadows.
};

struct Sensor {
    bool night=false, waiting=false;
    uint32_t since=0;
};

// Readings between the two limits keep the current state.
inline bool update(Sensor &s,int mv,uint32_t now,Limits l) {
    const bool wanted=s.night ? mv>l.dayMv : mv>=l.nightMv;
    if(wanted==s.night) s.waiting=false;
    else if(!s.waiting) {
        s.waiting=true;
        s.since=now;
    } else if(now-s.since>=l.dwellMs) {
        s.night=wanted;
        s.waiting=false;
    }
    return s.night;
}

// One step of the fade, a sixteenth of the remaining distance.
constexpr int step(int now,int goal) {
    return now==goal ? now :
           now<goal ? now+((goal-now)/16>0 ? (goal-now)/16 : 1) :
                      now-((now-goal)/16>0 ? (now-goal)/16 : 1);
}
}
