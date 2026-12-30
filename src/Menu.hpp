#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "Settings.hpp"
#include "Touch.hpp"
#include "Portal.hpp"
#include "Alarm.hpp"

// Tap the clock to open. Tap a row to change it. More turns the page.
// Done or 20 idle seconds closes.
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

inline void draw(TFT_eSPI &lcd) {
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
        page=0;
        touched=now;
        before=settings::now;
        draw(lcd);
        return Open;
    }
    if(!tap.fresh) return now-touched>=idleMs ? close(lcd) : Open;
    touched=now;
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
        if(target==AlarmTest) alarmclock::chirp();
        else if(target!=None && target!=Wifi && target!=Version && by) {
            advance(settings::now,target,by);
            drawValue(lcd,target);
            if((target==Theme || target==Crew) && preview) preview(lcd);
        }
    }
    return Open;
}
}
