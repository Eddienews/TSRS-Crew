#pragma once
#include <Arduino.h>
#include "NightModel.hpp"
#include "LiveTime.hpp"
#include "Settings.hpp"

// Night mode: follows the hours chosen on the menu once the clock has the time.
namespace night {
static bool inside=false, awake=false;
static uint32_t awakeUntil=0;

inline void wake(uint32_t now) {
    awake=true;
    awakeUntil=now+nightmodel::wakeMs;
}

// The screen is off and the next touch should only light it.
inline bool asleep() { return inside && settings::now.night==nightmodel::Dark && !awake; }

// busy: something on screen needs to be seen, so stay lit until it is over.
inline void tick(uint32_t now,bool busy) {
    static time_t last=0;
    const time_t utc=time(nullptr);
    if(utc!=last) {
        last=utc;
        tm local{};
        bool next=false;
        if(live::synced.load() && settings::now.night!=nightmodel::Off) {
            autozone::localTime(utc,local);
            next=nightmodel::within(local.tm_hour,settings::now.nightFrom,settings::now.nightUntil);
        }
        if(next!=inside) Serial.printf("Night mode %s\n",next ? "began" : "ended");
        inside=next;
    }
    if(busy) wake(now);
    else if(awake && int32_t(now-awakeUntil)>=0) awake=false;
}

inline uint8_t light(uint8_t chosen) {
    return nightmodel::light(chosen,settings::now.night,inside,awake);
}
}
