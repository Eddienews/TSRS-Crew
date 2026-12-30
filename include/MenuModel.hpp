#pragma once
#include <stdint.h>
#include <stdio.h>
#include "Themes.hpp"
#include "TimeModel.hpp"

// Settings menu layout and touch mapping, free of Arduino calls for host tests.
namespace menu {
struct Settings {
    uint8_t twelveHour=0; // 0 = 24-hour, 1 = 12-hour
    uint8_t date=0;       // 0 = dd/mm/yyyy, 1 = mm/dd/yyyy, 2 = yyyy-mm-dd
    uint8_t light=0;      // 0 = follow the sensor, 1 = always bright, 2 = always dim
    uint8_t theme=0;      // Index into themes::palettes
    uint8_t crew=0;       // Index into themes::outfits
    uint8_t alarmOn=0;    // Rings every day at the time below
    uint8_t alarmHour=7;  // 0 to 23, whatever the display format
    uint8_t alarmMinute=0;
};
inline bool valid(const Settings &s) {
    return s.twelveHour<2 && s.date<3 && s.light<3 &&
           s.theme<themes::paletteCount && s.crew<themes::outfitCount &&
           s.alarmOn<2 && s.alarmHour<24 && s.alarmMinute<60;
}
inline bool same(const Settings &a,const Settings &b) {
    return a.twelveHour==b.twelveHour && a.date==b.date && a.light==b.light &&
           a.theme==b.theme && a.crew==b.crew && a.alarmOn==b.alarmOn &&
           a.alarmHour==b.alarmHour && a.alarmMinute==b.alarmMinute;
}

// A 40-pixel title, four 40-pixel rows and a 40-pixel bar holding More and
// Done. The second page has two rows and a preview where the others would be.
// Wifi, AlarmTest and Update are actions, not values: Wi-Fi setup, a short
// burst of the alarm sound, and a check for newer firmware. Version only
// shows what the clock is running. The Set targets change the clock itself
// and TimeSource says where its time came from.
enum Target : int8_t { None=-1, Hours, Date, Light, Wifi, Theme, Crew,
                       AlarmOn, AlarmHour, AlarmMinute, AlarmTest,
                       SetHour, SetMinute, SetDay, SetMonth, SetYear, TimeSource, ClockChip,
                       Version, Update, More, Done };
constexpr int titleHeight=40, rowHeight=40, rows=4, pages=6, timePage=3;
constexpr Target layout[pages][rows]={{Hours,Date,Light,Wifi},{Theme,Crew,None,None},
                                      {AlarmOn,AlarmHour,AlarmMinute,AlarmTest},
                                      {SetHour,SetMinute,TimeSource,None},
                                      {SetDay,SetMonth,SetYear,None},
                                      {Version,Update,ClockChip,None}};
constexpr const char *titles[pages]={"SETTINGS","LOOK","ALARM","TIME","DATE","ABOUT"};
static const char *about=""; // Firmware version text, set at startup.

// What the TIME and DATE pages show. The network sets the clock while it is
// connected, so the rows are locked then.
enum Source : uint8_t { NotSet, ByHand, FromWifi, FromBattery };
static uint8_t clockChip=0; // Battery clock module: 0 none, 1 fitted but not set, 2 running.
static timemodel::Wall wall;
static Source timeSource=NotSet;
static bool timeLocked=false;
inline bool timeField(Target target) { return target>=SetHour && target<=SetYear; }
inline timemodel::Field fieldOf(Target target) { return timemodel::Field(target-SetHour); }

// These rows have a minus button, the value, then a plus button.
inline bool stepper(Target target) {
    return target==AlarmHour || target==AlarmMinute || (timeField(target) && !timeLocked);
}
constexpr int minusX=170, valueX=236, plusX=298;
inline int direction(int x) { return x>=valueX ? 1 : x>=140 ? -1 : 0; }

inline Target hit(int x,int y,int page) {
    if(x<0 || x>=320 || y<titleHeight || y>=240 || page<0 || page>=pages) return None;
    int row=(y-titleHeight)/rowHeight;
    return row<rows ? layout[page][row] : x<160 ? More : Done;
}

// Where a target is drawn on its page, or -1.
inline int rowOf(Target target) {
    for(int page=0;page<pages;++page) for(int row=0;row<rows;++row)
        if(target!=None && layout[page][row]==target) return row;
    return -1;
}

// Steppers move by the given direction. Minutes go in fives.
inline void advance(Settings &s,Target target,int by=1) {
    if(target==AlarmOn) s.alarmOn=!s.alarmOn;
    else if(target==AlarmHour) s.alarmHour=uint8_t((s.alarmHour+24+by)%24);
    else if(target==AlarmMinute) s.alarmMinute=uint8_t((s.alarmMinute-s.alarmMinute%5+60+5*by)%60);
    else if(target==Hours) s.twelveHour=(s.twelveHour+1)%2;
    else if(target==Date) s.date=(s.date+1)%3;
    else if(target==Light) s.light=(s.light+1)%3;
    else if(target==Theme) s.theme=(s.theme+1)%themes::paletteCount;
    else if(target==Crew) s.crew=(s.crew+1)%themes::outfitCount;
}

inline const char *label(Target target) {
    return target==Hours ? "Hours" : target==Date ? "Date" : target==Light ? "Light" :
           target==Wifi ? "Wi-Fi" : target==Theme ? "Theme" : target==Crew ? "Crew" :
           target==AlarmOn ? "Alarm" : target==AlarmHour ? "Hour" :
           target==AlarmMinute ? "Minute" : target==AlarmTest ? "Sound" :
           target==SetHour ? "Hour" : target==SetMinute ? "Minute" : target==SetDay ? "Day" :
           target==SetMonth ? "Month" : target==SetYear ? "Year" : target==TimeSource ? "Set by" : target==ClockChip ? "Clock chip" :
           target==Version ? "Version" : "Update";
}

inline const char *value(const Settings &s,Target target) {
    static const char *const hours[]={"24-hour","12-hour"};
    static const char *const dates[]={"DD/MM/YYYY","MM/DD/YYYY","YYYY-MM-DD"};
    static const char *const lights[]={"Auto","Bright","Dim"};
    // One shared buffer: use the text before asking for another number.
    static char number[8];
    static const char *const months[]={"Jan","Feb","Mar","Apr","May","Jun",
                                       "Jul","Aug","Sep","Oct","Nov","Dec"};
    static const char *const sources[]={"Not set","Hand","Wi-Fi","Battery"};
    static const char *const chips[]={"None","Not set","Running"};
    if(target==ClockChip) return chips[clockChip%3];
    if(target==AlarmHour || target==SetHour) {
        const int hour=target==SetHour ? wall.hour : s.alarmHour;
        if(s.twelveHour) snprintf(number,sizeof(number),"%d %s",hour%12 ? hour%12 : 12,
                                  hour<12 ? "AM" : "PM");
        else snprintf(number,sizeof(number),"%02d",hour);
        return number;
    }
    if(target==AlarmMinute || target==SetMinute) {
        snprintf(number,sizeof(number),"%02d",target==SetMinute ? wall.minute : s.alarmMinute);
        return number;
    }
    if(target==SetDay || target==SetYear) {
        snprintf(number,sizeof(number),"%d",target==SetDay ? wall.day : wall.year);
        return number;
    }
    if(target==SetMonth) return months[(wall.month+11)%12];
    if(target==TimeSource) return sources[timeSource];
    if(target==AlarmOn) return s.alarmOn ? "On" : "Off";
    if(target==AlarmTest) return "Play";
    if(target==Version) return about;
    if(target==Update) return "Check";
    return target==Hours ? hours[s.twelveHour] : target==Date ? dates[s.date] :
           target==Light ? lights[s.light] : target==Theme ? themes::palettes[s.theme].name :
           target==Crew ? themes::outfits[s.crew].name : "Set up";
}
}

namespace touchmap {
// Raw controller readings at the screen edges. An axis runs backwards when
// its first value is the larger one.
struct Calibration {
    int left,right,top,bottom;
    bool swapped; // The controller's X channel follows the screen's vertical axis.
};
struct Point { int x,y; };

inline int scale(int raw,int from,int to,int size) {
    int v=(raw-from)*(size-1)/(to-from);
    return v<0 ? 0 : v>=size ? size-1 : v;
}

inline Point screen(int rawX,int rawY,Calibration c) {
    return {scale(c.swapped?rawY:rawX,c.left,c.right,320),
            scale(c.swapped?rawX:rawY,c.top,c.bottom,240)};
}
}
