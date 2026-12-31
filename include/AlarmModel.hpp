#pragma once
#include <time.h>
#include "MenuModel.hpp"

// Daily alarm rules, free of Arduino calls for host tests.
namespace alarmmodel {
constexpr uint32_t ringMs=120000; // Gives up after two minutes.
constexpr uint32_t chirpMs=600;   // Length of the menu's sound test.

struct Ring { long lastKey=-1; };

// weekday counts from Sunday as 0, as tm_wday does.
constexpr bool onDay(uint8_t days,int weekday) {
    return days==1 ? weekday>=1 && weekday<=5 : days==2 ? weekday==0 || weekday==6 : true;
}
constexpr uint32_t snoozeMs(uint8_t snooze) { return snooze==1 ? 300000u : snooze==2 ? 600000u : 0; }

// While it rings with snooze on, the left half of the screen snoozes and the
// right half stops. With snooze off a touch anywhere stops.
enum Answer : uint8_t { Snooze, Stop };
constexpr Answer answer(int x,uint8_t snooze) { return snooze && x<160 ? Snooze : Stop; }

// True once per matching minute, so stopping the alarm keeps it stopped.
inline bool due(Ring &ring,const menu::Settings &s,const tm &local) {
    if(!s.alarmOn || local.tm_hour!=s.alarmHour || local.tm_min!=s.alarmMinute ||
       !onDay(s.alarmDays,local.tm_wday)) return false;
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
