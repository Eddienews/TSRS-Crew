#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "Settings.hpp"
#include "Touch.hpp"
#include "Portal.hpp"
#include "Alarm.hpp"
#include "Network.hpp"
#include "Rtc.hpp"
#include "Text.hpp"
#include <sys/time.h>

// Tap the clock to open. Tap a row to change it. More turns the page.
// Done or 20 idle seconds closes. Holding a minus or plus button repeats it.
namespace menu {
enum State : uint8_t { Closed, Open, JustClosed, WantsUpdate, WantsTouch };
constexpr uint16_t paper=0x10e4, rule=0x7410, accent=0x3fee, button=0x0842;
constexpr uint32_t idleMs=20000;
static bool open=false;
static int page=0;
static uint32_t touched=0;
static Settings before;
static bool armed=false; // Wi-Fi setup restarts the clock, so it takes two taps.
// Draws the chosen theme and crew between y=121 and y=199 on the second page.
static void (*preview)(TFT_eSPI &)=nullptr;
// Setting the clock by hand. fallback is where the rows start before the
// time is known.
static timemodel::Wall fallback;
static bool clockTouched=false;
static uint32_t clockSaved=0;
static long shownKey=-1;
static Target repeating=None;
static int repeatBy=0;
static uint32_t repeatAt=0;
static int zoneBefore=0;

inline timemodel::Wall wallAt(int64_t utc) {
    tm local{};
    autozone::localTime(time_t(utc),local);
    return timemodel::of(local);
}

// The saved time zone choice. Call before anything reads the local time.
inline void loadZone() {
    char name[40];
    settings::savedZone(name,sizeof(name));
    zoneChoice=0;
    for(int i=0;i<cityCount && name[0];++i) if(!strcmp(name,cities[i].zone)) zoneChoice=i+1;
    autozone::chosen=zoneChoice ? zones::find(cities[zoneChoice-1].zone) : nullptr;
    if(!autozone::chosen) zoneChoice=0;
    Serial.printf("Zone choice %s\n",zoneChoice ? cities[zoneChoice-1].zone : "automatic");
}

// What the ZONE page shows under the choice.
inline void readZone() {
    zoneFrom=autozone::chosen ? ZoneChosen : clockcfg::timezone ? ZoneDefault :
             autozone::active ? ZoneWifi :
             network::state==network::Connected && !autozone::lookup.complete ? ZoneChecking :
             getenv("TZ") ? ZoneDefault : ZoneNone;
    if(live::synced.load()) offsetText(rtc::localOffset(time(nullptr)));
    else snprintf(zoneOffset,sizeof(zoneOffset),"--");
}

// Follows zoneChoice. A clock set by hand keeps the time on its face: the
// owner set what the wall says, so the zone must not move it. A clock set by
// the network or its battery module holds true UTC and moves to the new zone.
inline void applyZone() {
    const zones::Zone *next=zoneChoice ? zones::find(cities[zoneChoice-1].zone) : nullptr;
    const bool keepFace=live::synced.load() && live::manual.load() && !rtc::carried;
    const timemodel::Wall face=wallAt(time(nullptr));
    autozone::choose(next);
    if(keepFace) {
        timeval tv{time_t(timemodel::utc(face,wallAt)),0};
        settimeofday(&tv,nullptr);
        fallback=face;
        clockTouched=true;
        rtc::set();
    }
    readZone();
}

inline void storeZone() {
    if(zoneChoice==zoneBefore) return;
    const char *name=zoneChoice ? cities[zoneChoice-1].zone : "";
    Serial.printf("Zone choice %s %s\n",zoneChoice ? name : "automatic",
                  settings::saveZone(name) ? "saved" : "not saved");
    zoneBefore=zoneChoice;
}

inline void loadClock() {
    fallback=timemodel::Wall{};
    fallback.year=atoi(__DATE__+7);
    const timemodel::Wall saved=timemodel::fromFlat(settings::savedClock());
    if(timemodel::valid(saved)) fallback=saved;
    if(!timemodel::valid(fallback)) fallback=timemodel::Wall{};
    wall=fallback;
}

inline void readClock() {
    timeLocked=network::state==network::Connected;
    timeSource=!live::synced.load() ? NotSet : !live::manual.load() ? FromWifi :
               rtc::carried ? FromBattery : ByHand;
    clockChip=rtc::state;
    wall=live::synced.load() ? wallAt(time(nullptr)) : fallback;
}

// Changes when anything the TIME and DATE pages show has changed.
inline long clockKey() { return long(timemodel::flat(wall)/60)*8+timeSource*2+timeLocked; }

inline void setClock(Target target,int by) {
    readClock();
    if(timeLocked) return;
    timemodel::step(wall,fieldOf(target),by);
    timeval tv{time_t(timemodel::utc(wall,wallAt)),0};
    settimeofday(&tv,nullptr);
    live::manual=true;
    live::synced=true;
    fallback=wall;
    clockTouched=true;
    rtc::set();
    readClock();
}

inline void storeClock(uint32_t now) {
    readClock();
    const bool saved=settings::saveClock(timemodel::flat(wall));
    Serial.printf("Time set by hand %04d-%02d-%02d %02d:%02d:%02d %s\n",wall.year,wall.month,wall.day,
                  wall.hour,wall.minute,wall.second,saved ? "saved" : "not saved");
    clockSaved=now;
    clockTouched=false;
}

// Call from the main loop. Keeps the stored time within an hour of the clock.
inline void keepClock(uint32_t now) {
    alarmclock::hold=open && clockTouched;
    if(!open && live::manual.load() && now-clockSaved>=3600000u) storeClock(now);
}

inline void drawValue(TFT_eSPI &lcd,Target target) {
    int y=titleHeight+rowHeight*rowOf(target);
    if(banner(target)) {
        lcd.fillRect(0,y+4,320,rowHeight-8,paper);
        lcd.setTextSize(2);
        lcd.setTextColor(TFT_WHITE,paper);
        lcd.setTextDatum(MC_DATUM);
        text::say(lcd,value(settings::now,target),160,y+rowHeight/2);
        return;
    }
    const bool full=wide(target);
    lcd.fillRect(full ? 0 : 150,y+4,full ? 320 : 170,rowHeight-8,paper);
    lcd.setTextSize(2);
    lcd.setTextColor(accent,paper);
    if(stepper(target)) {
        const int minus=full ? wideMinusX : minusX, plus=full ? widePlusX : plusX;
        lcd.setTextDatum(MC_DATUM);
        text::draw(lcd,lang::tr(label(target),value(settings::now,target)),full ? 160 : valueX,y+rowHeight/2);
        for(int x : {minus,plus}) {
            lcd.drawRoundRect(x-18,y+5,36,rowHeight-10,6,accent);
            lcd.drawString(x==minus ? "-" : "+",x,y+rowHeight/2);
        }
        return;
    }
    lcd.setTextDatum(MR_DATUM);
    text::draw(lcd,target==Wifi && armed ? lang::tr("Tap again") :
               lang::tr(label(target),value(settings::now,target)),304,y+rowHeight/2);
}

inline void drawRows(TFT_eSPI &lcd) {
    for(int row=0;row<rows;++row) if(layout[page][row]!=None) drawValue(lcd,layout[page][row]);
}

inline void draw(TFT_eSPI &lcd) {
    clockMs=millis();
    readClock();
    readZone();
    shownKey=clockKey();
    lcd.fillScreen(paper);
    lcd.setTextSize(2);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(TFT_WHITE,paper);
    text::say(lcd,titles[page],160,titleHeight/2);
    for(int row=0;row<rows;++row) {
        const Target target=layout[page][row];
        if(target==None) continue;
        int y=titleHeight+rowHeight*row;
        lcd.drawFastHLine(0,y-1,320,rule);
        lcd.setTextSize(2);
        lcd.setTextDatum(ML_DATUM);
        lcd.setTextColor(TFT_WHITE,paper);
        if(!wide(target) && !banner(target)) text::say(lcd,label(target),16,y+rowHeight/2);
        drawValue(lcd,target);
    }
    if(page==lookPage && preview) {
        lcd.drawFastHLine(0,titleHeight+rowHeight*2-1,320,rule);
        preview(lcd);
    }
    int y=titleHeight+rowHeight*rows;
    lcd.drawFastHLine(0,y-1,320,rule);
    lcd.setTextSize(2);
    lcd.setTextDatum(MC_DATUM);
    lcd.drawRoundRect(20,y+4,120,32,6,accent);
    lcd.setTextColor(accent,paper);
    text::say(lcd,titles[(page+1)%pages],80,y+20);
    lcd.fillRoundRect(180,y+4,120,32,6,accent);
    lcd.setTextColor(button,accent);
    text::say(lcd,"DONE",240,y+20);
}

inline State close(TFT_eSPI &lcd) {
    open=false;
    armed=false;
    repeating=None;
    if(clockTouched) storeClock(millis());
    lcd.setTextDatum(TL_DATUM);
    storeZone();
    if(!same(before,settings::now))
        Serial.printf("Settings %s hours=%s date=%s light=%s theme=%s crew=%s alarm=%s %02d:%02d\n",
                      settings::save()?"saved":"not saved",value(settings::now,Hours),
                      value(settings::now,Date),value(settings::now,Light),
                      value(settings::now,Theme),value(settings::now,Crew),
                      value(settings::now,AlarmOn),settings::now.alarmHour,settings::now.alarmMinute);
    if(!same(before,settings::now))
        Serial.printf("Night screen=%s from %02d until %02d\n",value(settings::now,NightMode),
                      settings::now.nightFrom,settings::now.nightUntil);
    return JustClosed;
}

// Returns Open while the menu owns the screen.
inline State tick(TFT_eSPI &lcd,uint32_t now,bool allowed) {
    touch::Tap tap=touch::poll(now);
    if(!open) {
        if(!tap.fresh || !allowed) return Closed;
        open=true;
        page=live::synced.load() ? 0 : timePage; // A clock without the time asks for it first.
        touched=now;
        before=settings::now;
        zoneBefore=zoneChoice;
        draw(lcd);
        return Open;
    }
    if(!tap.fresh) {
        if(repeating!=None && touch::down) {
            if(int32_t(now-repeatAt)<0) return Open;
            repeatAt=now+120;
            touched=now;
            if(timeField(repeating)) {
                setClock(repeating,repeatBy);
                shownKey=clockKey();
                drawRows(lcd);
            } else {
                advance(settings::now,repeating,repeatBy);
                if(repeating==ZonePick) {
                    applyZone();
                    drawRows(lcd);
                } else drawValue(lcd,repeating);
            }
            return Open;
        }
        repeating=None;
        if(page==timerPage && (countdown.running || stopwatch.state==timermodel::Stopwatch::Running)) {
            // The running times count on the page, a second at a time.
            static uint32_t shownSecond=0;
            if(now/1000u!=shownSecond) {
                shownSecond=now/1000u;
                clockMs=now;
                drawValue(lcd,TimerRun);
                drawValue(lcd,StopwatchRun);
            }
        }
        if(page==timePage || page==timePage+1) {
            readClock();
            if(clockKey()!=shownKey) {
                shownKey=clockKey();
                drawRows(lcd);
            }
        }
        return now-touched>=idleMs ? close(lcd) : Open;
    }
    touched=now;
    repeating=None;
    const Target target=hit(tap.at.x,tap.at.y,page);
    if(target==Done) return close(lcd);
    if(target==Update) {
        close(lcd);
        return WantsUpdate;
    }
    if(target==TouchSetup) {
        close(lcd);
        return WantsTouch;
    }
    if(target==Wifi && armed) {
        if(!same(before,settings::now)) settings::save();
        storeZone();
        if(portal::request()) ESP.restart();
        Serial.println("Portal request failed");
    }
    const bool disarm=armed;
    armed=target==Wifi && !armed;
    if(target==More) {
        page=(page+1)%pages;
        draw(lcd);
    } else {
        if((disarm || armed) && page==pages-1) drawValue(lcd,Wifi);
        const int by=stepper(target) ? direction(target,tap.at.x) : 1;
        if(stepper(target) && by) {
            repeating=target;
            repeatBy=by;
            repeatAt=now+500;
        }
        clockMs=now;
        if(target==TimerRun) {
            if(countdown.running) countdown.cancel();
            else countdown.start(now,settings::now.timerMinutes);
            Serial.printf("Timer %s\n",countdown.running ? "started" : "cancelled");
            drawValue(lcd,TimerRun);
        } else if(target==StopwatchRun) {
            stopwatch.tap(now);
            drawValue(lcd,StopwatchRun);
        } else if(target==AlarmTest) alarmclock::chirp();
        else if(timeField(target)) {
            if(by && !timeLocked) {
                setClock(target,by);
                shownKey=clockKey();
                drawRows(lcd);
            }
        } else if(target!=None && target!=Wifi && target!=Version && target!=TimeSource && target!=ClockChip &&
                  target!=ZoneOffset && target!=ZoneSource && target!=TouchSetup &&
                  target!=WeatherNow && target!=WeatherCredit && by) {
            advance(settings::now,target,by);
            if(target==ZonePick) {
                applyZone();
                drawRows(lcd);
            } else if(target==Language) {
                lang::now=settings::now.language; // Every text on the page changes.
                draw(lcd);
            } else drawValue(lcd,target);
            if((target==Theme || target==Crew) && preview) preview(lcd);
        }
    }
    return Open;
}
}
