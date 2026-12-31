#pragma once
#include <TFT_eSPI.h>
#include <Preferences.h>
#include "Touch.hpp"
#include "Text.hpp"

// Touch calibration by the owner: four crosses to press, from the SYSTEM
// page or by holding a finger anywhere on the screen for ten seconds. The
// hold needs no accurate touch, so it rescues a clock whose menu cannot be
// reached. The result is stored on the clock and replaces the build's value.
namespace touchsetup {
constexpr uint32_t holdMs=10000, patienceMs=30000;
constexpr uint16_t paper=0x10e4, accent=0x3fee, warn=0xfd20;

struct Stored { int32_t left,right,top,bottom; uint8_t swapped; };

// Call after touch::begin().
inline void load() {
    Preferences prefs;
    Stored saved{};
    if(!prefs.begin("crew-set",false) || prefs.getBytesLength("touch")!=sizeof(saved) ||
       prefs.getBytes("touch",&saved,sizeof(saved))!=sizeof(saved)) return;
    const touchmap::Calibration c{saved.left,saved.right,saved.top,saved.bottom,saved.swapped!=0};
    if(!touchmap::usable(c)) return;
    touch::calibration=c;
    Serial.printf("Touch calibration from the clock %d,%d,%d,%d,%s\n",c.left,c.right,c.top,c.bottom,
                  c.swapped ? "true" : "false");
}

inline bool save(const touchmap::Calibration &c) {
    Preferences prefs;
    const Stored out{c.left,c.right,c.top,c.bottom,uint8_t(c.swapped)};
    return prefs.begin("crew-set",false) && prefs.putBytes("touch",&out,sizeof(out))==sizeof(out);
}

inline void prompt(TFT_eSPI &lcd,const char *words,uint16_t color) {
    lcd.fillScreen(paper);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextSize(2);
    lcd.setTextColor(color,paper);
    text::say(lcd,words,160,120);
}

// Waits for the finger to lift. False if it never does.
inline bool released() {
    const uint32_t began=millis();
    for(int quiet=0;quiet<20;) {
        if(millis()-began>=patienceMs) return false;
        delay(15);
        quiet=touch::sample().z<touch::pressure ? quiet+1 : 0;
    }
    return true;
}

// The steady reading of one press, or false if nobody presses.
inline bool pressed(touchmap::Point &at) {
    const uint32_t began=millis();
    long x=0,y=0;
    int taken=0;
    while(taken<16) {
        if(millis()-began>=patienceMs) return false;
        delay(15);
        const touch::Raw raw=touch::sample();
        if(digitalRead(touch::irq)==LOW && raw.z>=touch::pressure) {
            x+=raw.x; y+=raw.y;
            ++taken;
        } else x=y=taken=0;
    }
    at={int(x/16),int(y/16)};
    return true;
}

// Takes the screen until it is done. The caller redraws afterwards.
inline void run(TFT_eSPI &lcd) {
    Serial.println("Touch calibration started");
    bool done=false, saved=false;
    prompt(lcd,"Release",TFT_WHITE);
    for(int attempt=0;attempt<3 && !done && released();++attempt) {
        touchmap::Point raw[touchmap::targets];
        bool complete=true;
        for(int i=0;i<touchmap::targets && complete;++i) {
            const touchmap::Point target=touchmap::target[i];
            prompt(lcd,attempt ? "Try again" : "Press the cross",attempt ? warn : TFT_WHITE);
            lcd.drawFastHLine(target.x-12,target.y,25,TFT_WHITE);
            lcd.drawFastVLine(target.x,target.y-12,25,TFT_WHITE);
            complete=pressed(raw[i]);
            if(!complete) break;
            Serial.printf("Touch target %d,%d raw x=%d y=%d\n",target.x,target.y,raw[i].x,raw[i].y);
            prompt(lcd,"Release",TFT_WHITE);
            complete=released();
        }
        if(!complete) break; // Nobody there: leave things as they were.
        touchmap::Calibration found{};
        if(!touchmap::solve(raw,found)) {
            Serial.println("Touch calibration rejected");
            continue;
        }
        touch::calibration=found;
        saved=save(found);
        done=true;
        Serial.printf("Touch calibration %d,%d,%d,%d,%s %s\n",found.left,found.right,found.top,found.bottom,
                      found.swapped ? "true" : "false",saved ? "saved" : "not saved");
    }
    if(done) prompt(lcd,saved ? "Touch calibrated" : "Save failed",saved ? accent : warn);
    else {
        prompt(lcd,"Touch not changed",warn);
        Serial.println("Touch calibration left unchanged");
    }
    delay(1500);
    released();
    touch::forget(); // Or the hold that began this would still count, and begin it again.
    lcd.setTextDatum(TL_DATUM);
}
}
