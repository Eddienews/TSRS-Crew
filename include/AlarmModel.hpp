#pragma once
#include <time.h>
#include "MenuModel.hpp"

// Daily alarm rules, free of Arduino calls for host tests.
namespace alarmmodel {
constexpr uint32_t ringMs=120000; // Gives up after two minutes.
constexpr uint32_t chirpMs=600;   // Length of the menu's sound test.

struct Ring { long lastKey=-1; };

// True once per matching minute, so stopping the alarm keeps it stopped.
inline bool due(Ring &ring,const menu::Settings &s,const tm &local) {
    if(!s.alarmOn || local.tm_hour!=s.alarmHour || local.tm_min!=s.alarmMinute) return false;
    long key=(long(local.tm_year)*366+local.tm_yday)*1440+local.tm_hour*60+local.tm_min;
    if(key==ring.lastKey) return false;
    ring.lastKey=key;
    return true;
}

// Four short beeps each second. Returns the pitch in hertz, or 0 for silence.
inline int toneAt(uint32_t elapsedMs) {
    uint32_t beat=elapsedMs%1000;
    return beat<600 && beat%150<90 ? 2300 : 0;
}
}
