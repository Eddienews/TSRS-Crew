#pragma once
#include <Arduino.h>
#include "MenuModel.hpp"

// The CYD wires its XPT2046 to pins of its own, away from the display bus,
// so it is clocked by hand. A reading takes about half a millisecond.
namespace touch {
constexpr int clk=25, mosi=32, miso=39, cs=33, irq=36;
constexpr int pressure=CREW_TOUCH_PRESSURE;
constexpr touchmap::Calibration calibration{CREW_TOUCH_CALIBRATION};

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

struct Tap {
    bool fresh; // True once per press.
    touchmap::Point at;
};

// Call often. The interrupt pin also dips when the ADC samples the light
// sensor, so a press needs pressure on two readings 20 ms apart.
inline Tap poll(uint32_t now) {
    static uint32_t last=0;
    static uint8_t held=0, clear=2;
    static bool down=false;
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
            tap.fresh=true;
            tap.at=touchmap::screen(raw.x,raw.y,calibration);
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
