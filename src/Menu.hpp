#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "Settings.hpp"
#include "Touch.hpp"
#include "Portal.hpp"

// Tap the clock to open. Tap a row to change it. Done or 20 idle seconds closes.
namespace menu {
enum State : uint8_t { Closed, Open, JustClosed };
constexpr uint16_t paper=0x10e4, rule=0x7410, accent=0x3fee, button=0x0842;
constexpr uint32_t idleMs=20000;
static bool open=false;
static uint32_t touched=0;
static Settings before;
static bool armed=false; // Wi-Fi setup restarts the clock, so it takes two taps.

inline void drawValue(TFT_eSPI &lcd,Target row) {
    int y=titleHeight+rowHeight*row;
    lcd.fillRect(150,y+4,170,rowHeight-8,paper);
    lcd.setTextDatum(MR_DATUM);
    lcd.setTextColor(accent,paper);
    lcd.drawString(row==Wifi && armed ? "Tap again" : value(settings::now,row),304,y+rowHeight/2);
}

inline void draw(TFT_eSPI &lcd) {
    lcd.fillScreen(paper);
    lcd.setTextSize(2);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(TFT_WHITE,paper);
    lcd.drawString("SETTINGS",160,titleHeight/2);
    for(int row=0;row<rows;++row) {
        int y=titleHeight+rowHeight*row;
        lcd.drawFastHLine(0,y-1,320,rule);
        lcd.setTextDatum(ML_DATUM);
        lcd.setTextColor(TFT_WHITE,paper);
        lcd.drawString(label(Target(row)),16,y+rowHeight/2);
        drawValue(lcd,Target(row));
    }
    int y=titleHeight+rowHeight*rows;
    lcd.drawFastHLine(0,y-1,320,rule);
    lcd.fillRoundRect(100,y+4,120,32,6,accent);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(button,accent);
    lcd.drawString("DONE",160,y+20);
}

inline State close(TFT_eSPI &lcd) {
    open=false;
    armed=false;
    lcd.setTextDatum(TL_DATUM);
    if(!same(before,settings::now))
        Serial.printf("Settings %s hours=%s date=%s light=%s\n",settings::save()?"saved":"not saved",
                      value(settings::now,Hours),value(settings::now,Date),value(settings::now,Light));
    return JustClosed;
}

// Returns Open while the menu owns the screen.
inline State tick(TFT_eSPI &lcd,uint32_t now,bool allowed) {
    touch::Tap tap=touch::poll(now);
    if(!open) {
        if(!tap.fresh || !allowed) return Closed;
        open=true;
        touched=now;
        before=settings::now;
        draw(lcd);
        return Open;
    }
    if(tap.fresh) {
        touched=now;
        Target target=hit(tap.at.x,tap.at.y);
        if(target==Done) return close(lcd);
        lcd.setTextSize(2);
        if(target==Wifi && armed) {
            if(!same(before,settings::now)) settings::save();
            if(portal::request()) ESP.restart();
            Serial.println("Portal request failed");
        }
        const bool disarm=armed;
        armed=target==Wifi && !armed;
        if(disarm || armed) drawValue(lcd,Wifi);
        if(target!=None && target!=Wifi) {
            advance(settings::now,target);
            drawValue(lcd,target);
        }
    } else if(now-touched>=idleMs) return close(lcd);
    return Open;
}
}
