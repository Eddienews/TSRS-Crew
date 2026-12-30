#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "Settings.hpp"
#include "Touch.hpp"
#include "Portal.hpp"
#include "Alarm.hpp"
#include "Network.hpp"
#include "Rtc.hpp"
#include <sys/time.h>

// Tap the clock to open. Tap a row to change it. More turns the page.
// Done or 20 idle seconds closes. Holding a minus or plus button repeats it.
namespace menu {
enum State : uint8_t { Closed, Open, JustClosed, WantsUpdate };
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

inline timemodel::Wall wallAt(int64_t utc) {
    tm local{};
    autozone::localTime(time_t(utc),local);
    return timemodel::of(local);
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
    lcd.fillRect(150,y+4,170,rowHeight-8,paper);
    lcd.setTextSize(2);
    lcd.setTextColor(accent,paper);
    if(stepper(target)) {
        lcd.setTextDatum(MC_DATUM);
        lcd.drawString(value(settings::now,target),valueX,y+rowHeight/2);
        for(int x : {minusX,plusX}) {
            lcd.drawRoundRect(x-18,y+5,36,rowHeight-10,6,accent);
            lcd.drawString(x==minusX ? "-" : "+",x,y+rowHeight/2);
        }
        return;
    }
    lcd.setTextDatum(MR_DATUM);
    lcd.drawString(target==Wifi && armed ? "Tap again" : value(settings::now,target),304,y+rowHeight/2);
}

inline void drawRows(TFT_eSPI &lcd) {
    for(int row=0;row<rows;++row) if(layout[page][row]!=None) drawValue(lcd,layout[page][row]);
}

inline void draw(TFT_eSPI &lcd) {
    readClock();
    shownKey=clockKey();
    lcd.fillScreen(paper);
    lcd.setTextSize(2);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(TFT_WHITE,paper);
    lcd.drawString(titles[page],160,titleHeight/2);
    for(int row=0;row<rows;++row) {
        const Target target=layout[page][row];
        if(target==None) continue;
        int y=titleHeight+rowHeight*row;
        lcd.drawFastHLine(0,y-1,320,rule);
        lcd.setTextSize(2);
        lcd.setTextDatum(ML_DATUM);
        lcd.setTextColor(TFT_WHITE,paper);
        lcd.drawString(label(target),16,y+rowHeight/2);
        drawValue(lcd,target);
    }
    if(page==1 && preview) {
        lcd.drawFastHLine(0,titleHeight+rowHeight*2-1,320,rule);
        preview(lcd);
    }
    int y=titleHeight+rowHeight*rows;
    lcd.drawFastHLine(0,y-1,320,rule);
    lcd.setTextSize(2);
    lcd.setTextDatum(MC_DATUM);
    lcd.drawRoundRect(20,y+4,120,32,6,accent);
    lcd.setTextColor(accent,paper);
    lcd.drawString(titles[(page+1)%pages],80,y+20);
    lcd.fillRoundRect(180,y+4,120,32,6,accent);
    lcd.setTextColor(button,accent);
    lcd.drawString("DONE",240,y+20);
}

inline State close(TFT_eSPI &lcd) {
    open=false;
    armed=false;
    repeating=None;
    if(clockTouched) storeClock(millis());
    lcd.setTextDatum(TL_DATUM);
    if(!same(before,settings::now))
        Serial.printf("Settings %s hours=%s date=%s light=%s theme=%s crew=%s alarm=%s %02d:%02d\n",
                      settings::save()?"saved":"not saved",value(settings::now,Hours),
                      value(settings::now,Date),value(settings::now,Light),
                      value(settings::now,Theme),value(settings::now,Crew),
                      value(settings::now,AlarmOn),settings::now.alarmHour,settings::now.alarmMinute);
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
                drawValue(lcd,repeating);
            }
            return Open;
        }
        repeating=None;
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
    if(target==Wifi && armed) {
        if(!same(before,settings::now)) settings::save();
        if(portal::request()) ESP.restart();
        Serial.println("Portal request failed");
    }
    const bool disarm=armed;
    armed=target==Wifi && !armed;
    if(target==More) {
        page=(page+1)%pages;
        draw(lcd);
    } else {
        if((disarm || armed) && page==0) drawValue(lcd,Wifi);
        const int by=stepper(target) ? direction(tap.at.x) : 1;
        if(stepper(target) && by) {
            repeating=target;
            repeatBy=by;
            repeatAt=now+500;
        }
        if(target==AlarmTest) alarmclock::chirp();
        else if(timeField(target)) {
            if(by && !timeLocked) {
                setClock(target,by);
                shownKey=clockKey();
                drawRows(lcd);
            }
        } else if(target!=None && target!=Wifi && target!=Version && target!=TimeSource && target!=ClockChip && by) {
            advance(settings::now,target,by);
            drawValue(lcd,target);
            if((target==Theme || target==Crew) && preview) preview(lcd);
        }
    }
    return Open;
}
}
