#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <sys/time.h>
#include "RtcModel.hpp"
#include "LiveTime.hpp"
#include "Settings.hpp"

// Optional DS3231 clock module with its own battery, on the four-pin
// connector that carries GPIO22 and GPIO27. With one fitted the clock has
// the time as soon as it starts, with or without Wi-Fi. The module is set
// from the network and from the menu.
#ifndef CREW_RTC_SDA
#define CREW_RTC_SDA 27
#endif
#ifndef CREW_RTC_SCL
#define CREW_RTC_SCL 22
#endif

namespace rtc {
enum State : uint8_t { Absent, Stopped, Running };
static State state=Absent;
static bool carried=false; // The time on screen came from the module.
static bool pending=false; // The module is due to be set.
static uint32_t seenSync=0;
static long offset=0;      // Local minus UTC when the network last told us.

inline bool readBytes(uint8_t from,uint8_t *out,size_t count) {
    Wire.beginTransmission(rtcmodel::address);
    Wire.write(from);
    if(Wire.endTransmission(false)!=0) return false;
    if(Wire.requestFrom(int(rtcmodel::address),int(count))!=int(count)) return false;
    for(size_t i=0;i<count;++i) out[i]=Wire.read();
    return true;
}

inline bool writeBytes(uint8_t from,const uint8_t *in,size_t count) {
    Wire.beginTransmission(rtcmodel::address);
    Wire.write(from);
    Wire.write(in,count);
    return Wire.endTransmission()==0;
}

inline bool readTime(timemodel::Wall &w) {
    uint8_t raw[7];
    return readBytes(rtcmodel::timeRegister,raw,sizeof(raw)) && rtcmodel::decode(raw,w);
}

inline long localOffset(time_t utc) {
    tm local{};
    autozone::localTime(utc,local);
    return long(timemodel::flat(timemodel::of(local))-int64_t(utc));
}

inline void begin() {
    Wire.begin(CREW_RTC_SDA,CREW_RTC_SCL,100000);
    Wire.setTimeOut(20);
    offset=settings::savedOffset();
    if(!rtcmodel::offsetOk(offset)) offset=0;
    uint8_t status=0;
    Wire.beginTransmission(rtcmodel::address);
    if(Wire.endTransmission()!=0 || !readBytes(rtcmodel::statusRegister,&status,1)) {
        Serial.println("Clock module not found");
        return;
    }
    timemodel::Wall first;
    if((status&rtcmodel::stopped) || !readTime(first)) {
        state=Stopped;
        Serial.printf("Clock module found without a time, status=%02x\n",status);
        return;
    }
    // The module counts whole seconds. Wait for the next one to begin.
    timemodel::Wall now=first;
    for(uint32_t start=millis();millis()-start<1100;) {
        delay(4);
        timemodel::Wall next;
        if(readTime(next) && next.second!=first.second) {
            now=next;
            break;
        }
    }
    timeval tv{time_t(timemodel::flat(now)),0};
    settimeofday(&tv,nullptr);
    if(offset) {
        char zone[24];
        rtcmodel::zoneText(offset,zone,sizeof(zone));
        setenv("TZ",zone,1);
        tzset();
    }
    state=Running;
    carried=true;
    live::manual=true;
    live::synced=true;
    Serial.printf("Clock module gave %04d-%02d-%02d %02d:%02d:%02d UTC, offset %ld s\n",
                  now.year,now.month,now.day,now.hour,now.minute,now.second,offset);
}

inline void write(time_t utc) {
    uint8_t raw[7], control=0, status=0;
    rtcmodel::encode(timemodel::fromFlat(utc),raw);
    bool ok=writeBytes(rtcmodel::timeRegister,raw,sizeof(raw));
    if(ok && readBytes(rtcmodel::controlRegister,&control,1) && (control&rtcmodel::halted)) {
        control&=uint8_t(~rtcmodel::halted);
        ok=writeBytes(rtcmodel::controlRegister,&control,1);
    }
    if(ok && readBytes(rtcmodel::statusRegister,&status,1)) {
        status&=uint8_t(~rtcmodel::stopped);
        ok=writeBytes(rtcmodel::statusRegister,&status,1);
    } else ok=false;
    if(ok) state=Running;
    Serial.printf("Clock module %s\n",ok ? "set" : "did not accept the time");
}

// The clock was set on the menu.
inline void set() {
    carried=false;
    pending=true;
}

inline void tick(uint32_t now) {
    static uint32_t checked=0;
    if(live::lastSyncMs!=seenSync) { // The network set the clock.
        seenSync=live::lastSyncMs;
        carried=false;
        pending=true;
    }
    // Wait for the zone to be settled, not the stand-in used while it is looked up.
    const bool settled=clockcfg::timezone || autozone::lookup.complete;
    if(now-checked>=1000 && seenSync && settled && !live::manual.load()) {
        checked=now;
        const long current=localOffset(time(nullptr));
        if(current!=offset && rtcmodel::offsetOk(current)) {
            offset=current;
            Serial.printf("Zone offset %ld s %s\n",offset,settings::saveOffset(offset) ? "saved" : "not saved");
        }
    }
    if(!pending) return;
    if(state==Absent) {
        pending=false;
        return;
    }
    timeval tv{};
    gettimeofday(&tv,nullptr);
    if(tv.tv_usec>=30000) return; // Start the module's second with ours.
    pending=false;
    write(tv.tv_sec);
}
}
