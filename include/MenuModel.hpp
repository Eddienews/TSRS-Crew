#pragma once
#include <stdint.h>
#include <stdio.h>
#include "Themes.hpp"
#include "Lang.hpp"
#include "TimerModel.hpp"
#include "WeatherModel.hpp"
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
    uint8_t night=0;      // nightmodel::Mode: 0 = off, 1 = dim, 2 = screen off
    uint8_t nightFrom=22; // Hour it begins
    uint8_t nightUntil=7; // Hour it ends
    uint8_t alarmDays=0;  // 0 = every day, 1 = Monday to Friday, 2 = Saturday and Sunday
    uint8_t alarmSnooze=1; // 0 = no snooze, 1 = five minutes, 2 = ten minutes
    uint8_t alarmTone=0;  // 0 = a soft chime that grows louder, 1 = fast beeps
    uint8_t language=0;   // lang::Language
    uint8_t timerMinutes=5; // Length of the countdown timer
    uint8_t weather=1;    // 0 = off, 1 = Celsius, 2 = Fahrenheit
};
inline bool valid(const Settings &s) {
    return s.twelveHour<2 && s.date<3 && s.light<3 &&
           s.theme<themes::paletteCount && s.crew<themes::outfitCount &&
           s.alarmOn<2 && s.alarmHour<24 && s.alarmMinute<60 &&
           s.night<3 && s.nightFrom<24 && s.nightUntil<24 && s.alarmDays<3 && s.alarmSnooze<3 &&
           s.alarmTone<2 && s.language<lang::count &&
           s.timerMinutes>=timermodel::minMinutes && s.timerMinutes<=timermodel::maxMinutes &&
           s.weather<3;
}
inline bool same(const Settings &a,const Settings &b) {
    return a.twelveHour==b.twelveHour && a.date==b.date && a.light==b.light &&
           a.theme==b.theme && a.crew==b.crew && a.alarmOn==b.alarmOn &&
           a.alarmHour==b.alarmHour && a.alarmMinute==b.alarmMinute &&
           a.night==b.night && a.nightFrom==b.nightFrom && a.nightUntil==b.nightUntil &&
           a.alarmDays==b.alarmDays && a.alarmSnooze==b.alarmSnooze && a.alarmTone==b.alarmTone &&
           a.language==b.language && a.timerMinutes==b.timerMinutes && a.weather==b.weather;
}

// A 40-pixel title, four 40-pixel rows and a 40-pixel bar holding More and
// Done. The second page has two rows and a preview where the others would be.
// Wifi, AlarmTest, Update and TouchSetup are actions, not values: Wi-Fi
// setup, a short burst of the alarm sound, a check for newer firmware and
// touch calibration. Version only
// shows what the clock is running. The Set targets change the clock itself
// and TimeSource says where its time came from. ZonePick chooses the time
// zone, and the two rows under it show what the clock is using. The Night
// targets dim the screen or switch it off between two hours.
enum Target : int8_t { None=-1, Hours, Date, Light, Wifi, Theme, Crew,
                       AlarmOn, AlarmHour, AlarmMinute, AlarmTest,
                       SetHour, SetMinute, SetDay, SetMonth, SetYear, TimeSource, ClockChip,
                       ZonePick, ZoneOffset, ZoneSource, NightMode, NightFrom, NightUntil,
                       AlarmDays, AlarmSnooze, AlarmTone, Language, TouchSetup,
                       TimerMinutes, TimerRun, StopwatchRun, WeatherShow, WeatherNow, WeatherCredit,
                       Version, Update, More, Done };
constexpr int titleHeight=40, rowHeight=40, rows=4, pages=11, timerPage=1, lookPage=2, alarmPage=3, ringPage=4,
              nightPage=5, timePage=6, zonePage=8, weatherPage=9;
constexpr Target layout[pages][rows]={{Language,Hours,Date,Light},
                                      {TimerMinutes,TimerRun,StopwatchRun,None},{Theme,Crew,None,None},
                                      {AlarmOn,AlarmHour,AlarmMinute,AlarmTest},
                                      {AlarmDays,AlarmSnooze,AlarmTone,None},
                                      {NightMode,NightFrom,NightUntil,None},
                                      {SetHour,SetMinute,TimeSource,ClockChip},
                                      {SetDay,SetMonth,SetYear,None},
                                      {ZonePick,ZoneOffset,ZoneSource,None},
                                      {WeatherShow,WeatherNow,WeatherCredit,None},
                                      {Version,Update,Wifi,TouchSetup}};
constexpr const char *titles[pages]={"SETTINGS","TIMER","LOOK","ALARM","RING","NIGHT","TIME","DATE","ZONE","WEATHER","SYSTEM"};
static const char *about=""; // Firmware version text, set at startup.
static bool updateWaiting=false; // A newer version is known to be there.

// What the TIME and DATE pages show. The network sets the clock while it is
// connected, so the rows are locked then.
enum Source : uint8_t { NotSet, ByHand, FromWifi, FromBattery };
static uint8_t clockChip=0; // Battery clock module: 0 none, 1 fitted but not set, 2 running.
static timemodel::Wall wall;
static Source timeSource=NotSet;
static bool timeLocked=false;
inline bool timeField(Target target) { return target>=SetHour && target<=SetYear; }
inline timemodel::Field fieldOf(Target target) { return timemodel::Field(target-SetHour); }

// Time zones the owner can pick, west to east. Automatic comes first and
// asks the network. The second name is the one in zones::table. Then the
// city's latitude and longitude in hundredths of a degree, for the weather.
constexpr int16_t noPlace=32767;
struct City { const char *label, *zone; int16_t lat, lon; };
constexpr City cities[]={
    {"Honolulu","Pacific/Honolulu",2131,-15786},{"Anchorage","America/Anchorage",6122,-14990},
    {"Los Angeles","America/Los_Angeles",3405,-11824},{"Phoenix","America/Phoenix",3345,-11207},
    {"Denver","America/Denver",3974,-10499},{"Mexico City","America/Mexico_City",1943,-9913},
    {"Chicago","America/Chicago",4188,-8763},{"Bogota","America/Bogota",471,-7407},{"Lima","America/Lima",-1205,-7704},
    {"New York","America/New_York",4071,-7401},{"Toronto","America/Toronto",4365,-7938},
    {"Caracas","America/Caracas",1048,-6690},{"Manaus","America/Manaus",-312,-6002},{"Halifax","America/Halifax",4465,-6357},
    {"Santiago","America/Santiago",-3345,-7067},{"Sao Paulo","America/Sao_Paulo",-2355,-4663},
    {"Buenos Aires","America/Argentina/Buenos_Aires",-3460,-5838},{"Azores","Atlantic/Azores",3774,-2567},
    {"UTC","Etc/UTC",noPlace,noPlace},{"London","Europe/London",5151,-13},{"Lisbon","Europe/Lisbon",3872,-914},
    {"Lagos","Africa/Lagos",652,338},{"Madrid","Europe/Madrid",4042,-370},{"Paris","Europe/Paris",4886,235},
    {"Berlin","Europe/Berlin",5252,1340},{"Rome","Europe/Rome",4190,1250},{"Johannesburg","Africa/Johannesburg",-2620,2805},
    {"Cairo","Africa/Cairo",3004,3124},{"Athens","Europe/Athens",3798,2373},{"Kyiv","Europe/Kyiv",5045,3052},
    {"Jerusalem","Asia/Jerusalem",3177,3521},{"Istanbul","Europe/Istanbul",4101,2898},{"Moscow","Europe/Moscow",5576,3762},
    {"Riyadh","Asia/Riyadh",2471,4668},{"Nairobi","Africa/Nairobi",-129,3682},{"Tehran","Asia/Tehran",3569,5139},
    {"Dubai","Asia/Dubai",2520,5527},{"Karachi","Asia/Karachi",2486,6701},{"Kolkata","Asia/Kolkata",2257,8836},
    {"Dhaka","Asia/Dhaka",2381,9041},{"Bangkok","Asia/Bangkok",1376,10050},{"Jakarta","Asia/Jakarta",-621,10685},
    {"Shanghai","Asia/Shanghai",3123,12147},{"Hong Kong","Asia/Hong_Kong",2232,11417},{"Singapore","Asia/Singapore",135,10382},
    {"Perth","Australia/Perth",-3195,11586},{"Tokyo","Asia/Tokyo",3568,13969},{"Seoul","Asia/Seoul",3757,12698},
    {"Brisbane","Australia/Brisbane",-2747,15303},{"Adelaide","Australia/Adelaide",-3493,13860},
    {"Sydney","Australia/Sydney",-3387,15121},{"Auckland","Pacific/Auckland",-3685,17476}};
constexpr int cityCount=int(sizeof(cities)/sizeof(cities[0]));
static int zoneChoice=0;        // 0 = Automatic, otherwise cities[zoneChoice-1].
enum ZoneFrom : uint8_t { ZoneNone, ZoneDefault, ZoneChecking, ZoneWifi, ZoneChosen };
static ZoneFrom zoneFrom=ZoneNone;
static char zoneOffset[12]="--"; // Such as UTC-05:00, written by offsetText().

// Local time minus UTC, as the ZONE page shows it.
inline void offsetText(long seconds) {
    const long minutes=(seconds<0 ? -seconds : seconds)/60;
    snprintf(zoneOffset,sizeof(zoneOffset),"UTC%c%02ld:%02ld",seconds<0 ? '-' : '+',
             minutes/60%100,minutes%60);
}

// The countdown timer and the stopwatch. They are not settings: they run
// whether the menu is open or not. clockMs is the millisecond counter when
// the page was last drawn.
static timermodel::Countdown countdown;
static timermodel::Stopwatch stopwatch;
static uint32_t clockMs=0;

// The weather the clock face is showing, as text for the WEATHER page.
static char weatherNow[16]="--";
// The service's licence asks for this credit where the owner can find it.
constexpr const char *weatherCredit="Data from MET Norway";

// Where the clock is, for the weather: the chosen city, or else where the
// network placed it.
inline weathermodel::Place placeOf(int choice,weathermodel::Place network) {
    if(choice<=0 || choice>cityCount) return network;
    const City &city=cities[choice-1];
    return {city.lat,city.lon,city.lat!=noPlace};
}

// A line of text across the whole row, with no label.
inline bool banner(Target target) { return target==WeatherCredit; }

// These rows have a minus button, the value, then a plus button. A wide row
// has no label, so the buttons sit at the screen edges.
inline bool wide(Target target) { return target==ZonePick; }
inline bool stepper(Target target) {
    return target==AlarmHour || target==AlarmMinute || wide(target) || target==TimerMinutes ||
           target==NightFrom || target==NightUntil ||
           (timeField(target) && !timeLocked);
}
constexpr int minusX=170, valueX=236, plusX=298, wideMinusX=34, widePlusX=286;
inline int direction(int x) { return x>=valueX ? 1 : x>=140 ? -1 : 0; }
inline int direction(Target target,int x) { return wide(target) ? (x<160 ? -1 : 1) : direction(x); }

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
    else if(target==AlarmDays) s.alarmDays=(s.alarmDays+1)%3;
    else if(target==AlarmSnooze) s.alarmSnooze=(s.alarmSnooze+1)%3;
    else if(target==AlarmTone) s.alarmTone=(s.alarmTone+1)%2;
    else if(target==NightMode) s.night=(s.night+1)%3;
    else if(target==NightFrom) s.nightFrom=uint8_t((s.nightFrom+24+by)%24);
    else if(target==NightUntil) s.nightUntil=uint8_t((s.nightUntil+24+by)%24);
    else if(target==ZonePick) zoneChoice=(zoneChoice+(cityCount+1)+by%(cityCount+1))%(cityCount+1);
    else if(target==TimerMinutes) {
        const int span=timermodel::maxMinutes-timermodel::minMinutes+1;
        s.timerMinutes=uint8_t(timermodel::minMinutes+((s.timerMinutes-timermodel::minMinutes+by)%span+span)%span);
    }
    else if(target==WeatherShow) s.weather=(s.weather+1)%3;
    else if(target==Language) s.language=(s.language+1)%lang::count;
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
           target==AlarmDays ? "Days" : target==AlarmSnooze ? "Snooze" : target==AlarmTone ? "Tone" :
           target==NightMode ? "Screen" : target==NightFrom ? "From" : target==NightUntil ? "Until" :
           target==ZonePick ? "" : target==ZoneOffset ? "Offset" : target==ZoneSource ? "Source" : target==Language ? "Language" : target==TouchSetup ? "Touch" :
           target==WeatherShow ? "Show" : target==WeatherNow ? "Now" : target==WeatherCredit ? "" :
           target==TimerMinutes ? "Minutes" : target==TimerRun ? "Timer" : target==StopwatchRun ? "Stopwatch" :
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
    static const char *const froms[]={"Not set","Default","Checking","Wi-Fi","Chosen"};
    if(target==ClockChip) return chips[clockChip%3];
    if(target==ZonePick) return zoneChoice>0 && zoneChoice<=cityCount ? cities[zoneChoice-1].label : "Automatic";
    if(target==ZoneOffset) return zoneOffset;
    if(target==ZoneSource) return froms[zoneFrom%5];
    static const char *const nights[]={"Normal","Dim","Off"};
    static const char *const days[]={"Every day","Mon-Fri","Sat-Sun"};
    static const char *const snoozes[]={"Off","5 min","10 min"};
    if(target==TouchSetup) return "Calibrate";
    static const char *const weathers[]={"Off","Celsius","Fahrenheit"};
    if(target==WeatherShow) return weathers[s.weather%3];
    if(target==WeatherNow) return weatherNow;
    if(target==WeatherCredit) return weatherCredit;
    static char span[12];
    if(target==TimerMinutes) {
        snprintf(number,sizeof(number),"%d",s.timerMinutes);
        return number;
    }
    if(target==TimerRun) {
        if(!countdown.running) return "Start";
        timermodel::format(countdown.remaining(clockMs),span,sizeof(span));
        return span;
    }
    if(target==StopwatchRun) {
        if(stopwatch.state==timermodel::Stopwatch::Idle) return "Start";
        timermodel::format(stopwatch.elapsed(clockMs),span,sizeof(span));
        return span;
    }
    if(target==Language) return lang::names[s.language%lang::count];
    if(target==AlarmDays) return days[s.alarmDays%3];
    if(target==AlarmSnooze) return snoozes[s.alarmSnooze%3];
    if(target==AlarmTone) return s.alarmTone ? "Beeps" : "Chime";
    if(target==NightMode) return nights[s.night%3];
    if(target==AlarmHour || target==SetHour || target==NightFrom || target==NightUntil) {
        const int hour=target==SetHour ? wall.hour : target==NightFrom ? s.nightFrom :
                       target==NightUntil ? s.nightUntil : s.alarmHour;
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
    if(target==Update) return updateWaiting ? "Available" : "Check";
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

// Edges far enough apart to tell positions from each other.
inline bool usable(const Calibration &c) {
    const int across=c.right-c.left, down=c.bottom-c.top;
    return (across>=1500 || across<=-1500) && (down>=1500 || down<=-1500);
}

// Calibration by the owner: crosses 20 pixels in from each corner, pressed
// in this order.
constexpr int targets=4;
constexpr Point target[targets]={{20,20},{300,20},{300,220},{20,220}};

// Works out the edge readings from the raw reading at each cross. False if
// the presses do not agree with each other, as when a cross was missed.
inline bool solve(const Point raw[targets],Calibration &out) {
    auto apart=[](int a,int b) { return a>b ? a-b : b-a; };
    // Whichever channel changes more from left to right is the horizontal one.
    const bool swapped=apart(raw[0].y+raw[3].y,raw[1].y+raw[2].y)>apart(raw[0].x+raw[3].x,raw[1].x+raw[2].x);
    int across[targets], down[targets];
    for(int i=0;i<targets;++i) {
        across[i]=swapped ? raw[i].y : raw[i].x;
        down[i]=swapped ? raw[i].x : raw[i].y;
    }
    constexpr int slack=300;
    if(apart(across[0],across[3])>slack || apart(across[1],across[2])>slack ||
       apart(down[0],down[1])>slack || apart(down[2],down[3])>slack) return false;
    const int left=(across[0]+across[3])/2, right=(across[1]+across[2])/2;
    const int top=(down[0]+down[1])/2, bottom=(down[2]+down[3])/2;
    // The crosses are 280 and 200 pixels apart. Carry on to pixels 0, 319 and 239.
    out={left-(right-left)*20/280,right+(right-left)*19/280,
         top-(bottom-top)*20/200,bottom+(bottom-top)*19/200,swapped};
    return usable(out);
}

inline Point screen(int rawX,int rawY,Calibration c) {
    return {scale(c.swapped?rawY:rawX,c.left,c.right,320),
            scale(c.swapped?rawX:rawY,c.top,c.bottom,240)};
}
}
