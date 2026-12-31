#pragma once
#include <Arduino.h>
#include "MenuModel.hpp"

// The CYD wires its XPT2046 to pins of its own, away from the display bus,
// so it is clocked by hand. A reading takes about half a millisecond.
namespace touch {
constexpr int clk=25, mosi=32, miso=39, cs=33, irq=36;
constexpr int pressure=CREW_TOUCH_PRESSURE;
// The build's value, until the owner calibrates the clock: see TouchSetup.hpp.
static touchmap::Calibration calibration{CREW_TOUCH_CALIBRATION};

struct Raw { int x,y,z; };

inline void begin() {
    pinMode(cs,OUTPUT);
    digitalWrite(cs,HIGH);
    pinMode(clk,OUTPUT);
    digitalWrite(clk,LOW);
    pinMode(mosi,OUTPUT);
    pinMode(miso,INPUT);
    pinMode(irq,INPUT);
}

inline int exchange(uint8_t command) {
    uint32_t reply=0;
    for(int bit=23;bit>=0;--bit) {
        digitalWrite(mosi,bit>=16 && ((command>>(bit-16))&1));
        delayMicroseconds(2);
        digitalWrite(clk,HIGH);
        delayMicroseconds(2);
        reply=reply<<1 | uint32_t(digitalRead(miso));
        digitalWrite(clk,LOW);
    }
    return int((reply>>3)&0xfff); // One busy bit, twelve data bits, three spare.
}

// Every command leaves the pen interrupt enabled. The first position
// reading settles the drivers and is discarded.
inline Raw sample() {
    digitalWrite(cs,LOW);
    int z1=exchange(0xb0), z2=exchange(0xc0);
    exchange(0xd0);
    int x=exchange(0xd0);
    exchange(0x90);
    int y=exchange(0x90);
    digitalWrite(cs,HIGH);
    return {x,y,z1+4095-z2};
}

#ifdef CREW_TOUCH_CALIBRATE
// Bench aid: shows four targets and logs the raw reading at each, for
// working out CREW_TOUCH_CALIBRATION. Needs <TFT_eSPI.h> before this header.
inline void calibrate(TFT_eSPI &lcd) {
    const int targets[][2]={{20,20},{300,20},{300,220},{20,220}};
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextSize(2);
    for(const auto &target : targets) {
        lcd.fillScreen(TFT_BLACK);
        lcd.setTextColor(TFT_WHITE,TFT_BLACK);
        lcd.drawString("Press the cross",160,120);
        lcd.drawFastHLine(target[0]-12,target[1],25,TFT_WHITE);
        lcd.drawFastVLine(target[0],target[1]-12,25,TFT_WHITE);
        long x=0,y=0,z=0;
        int taken=0;
        while(taken<16) {
            delay(15);
            Raw raw=sample();
            if(digitalRead(irq)==LOW && raw.z>=pressure) {
                x+=raw.x; y+=raw.y; z+=raw.z;
                ++taken;
            } else x=y=z=taken=0;
        }
        Serial.printf("Calibrate target %d,%d raw x=%ld y=%ld z=%ld\n",target[0],target[1],x/16,y/16,z/16);
        lcd.fillScreen(TFT_BLACK);
        lcd.drawString("Release",160,120);
        for(int quiet=0;quiet<20;) {
            delay(15);
            quiet=sample().z<pressure ? quiet+1 : 0;
        }
    }
    lcd.setTextDatum(TL_DATUM);
}
#endif

struct Tap {
    bool fresh; // True once per press.
    touchmap::Point at;
};
static touchmap::Point landed{0,0}; // Where the most recent press landed.
static bool down=false;             // A finger is on the screen.
static uint32_t downSince=0;

// For a screen that read the panel itself: the finger seen before it began
// is no longer there, and must not count as still held.
inline void forget() { down=false; }

// How long the finger has been there, or 0.
inline uint32_t heldFor(uint32_t now) { return down ? now-downSince : 0; }

// Call often. The interrupt pin also dips when the ADC samples the light
// sensor, so a press needs pressure on two readings 20 ms apart.
inline Tap poll(uint32_t now) {
    static uint32_t last=0;
    static uint8_t held=0, clear=2;
    Tap tap{false,{0,0}};
    if(now-last<20) return tap;
    last=now;
    Raw raw{0,0,0};
    bool pressed=digitalRead(irq)==LOW;
    if(pressed) {
        raw=sample();
        pressed=raw.z>=pressure;
    }
    if(pressed) {
        clear=0;
        if(held<2 && ++held==2 && !down) {
            down=true;
            downSince=now;
            tap.fresh=true;
            tap.at=touchmap::screen(raw.x,raw.y,calibration);
            landed=tap.at;
#ifdef CREW_TOUCH_DEBUG
            Serial.printf("Touch raw x=%d y=%d z=%d screen %d,%d\n",raw.x,raw.y,raw.z,tap.at.x,tap.at.y);
#endif
        }
    } else {
        held=0;
        if(clear<2 && ++clear==2) down=false;
    }
    return tap;
}
}
