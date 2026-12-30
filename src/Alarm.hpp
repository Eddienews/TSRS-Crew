#pragma once
#include <Arduino.h>
#include "AlarmModel.hpp"
#include "LiveTime.hpp"
#include "Settings.hpp"

// Daily alarm on the CYD speaker connector. The board has an amplifier on
// GPIO26 but ships without a speaker, so the menu offers a sound test.
namespace alarmclock {
constexpr int speakerPin=26, channel=0;
static alarmmodel::Ring ring;
static bool ringing=false, chirping=false;
static bool hold=false; // The clock is being set, so passing the alarm time means nothing.
static uint32_t began=0;
static int pitch=0;

inline void begin() {
    ledcSetup(channel,2300,10);
    ledcWrite(channel,0);
    ledcAttachPin(speakerPin,channel);
}

inline void sound(int hertz) {
    if(hertz==pitch) return;
    pitch=hertz;
    ledcWriteTone(channel,hertz);
}

inline void stop() {
    if(ringing) Serial.println("Alarm stopped");
    ringing=chirping=false;
    sound(0);
}

inline void chirp() {
    if(ringing) return;
    chirping=true;
    began=millis();
}

inline void tick(uint32_t now) {
    static time_t last=0;
    time_t utc=time(nullptr);
    if(live::synced.load() && utc!=last && !hold) {
        last=utc;
        tm local{};
        autozone::localTime(utc,local);
        if(alarmmodel::due(ring,settings::now,local)) {
            ringing=true;
            chirping=false;
            began=now;
            Serial.printf("Alarm ringing %02d:%02d\n",local.tm_hour,local.tm_min);
        }
    }
    if(ringing && now-began>=alarmmodel::ringMs) stop();
    else if(chirping && now-began>=alarmmodel::chirpMs) stop();
    else if(ringing || chirping) sound(alarmmodel::toneAt(now-began));
}
}
