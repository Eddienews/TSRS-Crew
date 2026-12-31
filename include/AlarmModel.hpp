#pragma once
#include <time.h>
#include "MenuModel.hpp"

// Daily alarm rules, free of Arduino calls for host tests.
namespace alarmmodel {
constexpr uint32_t ringMs=120000; // Gives up after two minutes.
constexpr uint32_t chirpMs=900;   // Length of the menu's sound test.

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

// The chime: two falling notes every two seconds, E then C.
inline int chimeAt(uint32_t elapsedMs) {
    uint32_t beat=elapsedMs%2000;
    return beat<240 ? 659 : beat>=280 && beat<700 ? 523 : 0;
}

// Loudness as a percentage. The chime starts quietly and grows over 45
// seconds, changing only between chimes. The beeps are always full.
constexpr int chimeLevel(uint32_t elapsedMs) {
    return 10+int((elapsedMs-elapsedMs%2000>45000u ? 45000u : elapsedMs-elapsedMs%2000)*90u/45000u);
}
constexpr int testLevel=50; // The menu's sound test.

// Four short beeps each second. Returns the pitch in hertz, or 0 for silence.
inline int toneAt(uint32_t elapsedMs) {
    uint32_t beat=elapsedMs%1000;
    return beat<600 && beat%150<90 ? 2300 : 0;
}
}
