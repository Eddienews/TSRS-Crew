#ifdef CYD_CREW
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <sys/time.h>
#include "Crew.hpp"
#include "Network.hpp"
#include "LiveTime.hpp"
#include "Readout.hpp"
#ifdef CREW_NO_BLE
#include "PhoneStorage.hpp"
#else
#include "PhoneSetup.hpp"
#endif
#include "UsbWifi.hpp"
#include "Themes.hpp"
#ifdef CYD_AUTO_PANEL
#include "PanelDetect.hpp"
#endif
#ifdef CREW_AUTO_LIGHT
#include "Backlight.hpp"
#endif
#ifdef CREW_TOUCH_MENU
#ifndef CREW_AUTO_LIGHT
#error "CREW_TOUCH_MENU needs CREW_AUTO_LIGHT for its Light setting"
#endif
#include "Menu.hpp"
#include "Night.hpp"
#include "TouchSetup.hpp"
#include "Weather.hpp"
#include "KnownWifi.hpp"
#include "Update.hpp"
// Arduino would accept a freshly installed image as soon as it starts.
// Wait instead until it has joined Wi-Fi and set the time. See update::confirm.
extern "C" bool verifyRollbackLater() { return true; }
#endif

namespace {
using scene::Point;
using scene::Face;
TFT_eSPI lcd;
TFT_eSprite strip(&lcd);
constexpr int band=32;
// Startup and setup screens keep these fixed colours. The clock itself
// draws with the chosen palette and outfit.
constexpr uint16_t dark=0x10e4, green=0x3fee, steel=0x7410, yellow=0xff05;
const themes::Palette *look=&themes::palettes[0];
const themes::Outfit *suit=&themes::outfits[0];

crew::Plan plan;
crew::Pose actors[28];
int top;
bool buffered;

void box(int x,int y,int w,int h,uint16_t color) {
    strip.fillRect(x,y-top,w,h,color);
}

template<class Canvas>
void bar(Canvas &out,const Point *v,int x,int y) {
    for(int i=1;i<5;++i)
        out.fillTriangle(x+v[0].x,y+v[0].y,x+v[i].x,y+v[i].y,
                         x+v[i+1].x,y+v[i+1].y,look->fill);
    for(int i=0;i<6;++i) {
        const auto &end=v[(i+1)%6];
        out.drawLine(x+v[i].x,y+v[i].y,x+end.x,y+end.y,look->edge);
    }
}

template<class Canvas>
void colon(Canvas &out,int y0,int rows,bool on) {
    for(int y : {100,130}) if(y+4>=y0 && y-4<y0+rows) {
        out.fillCircle(160,y-y0,4,on?look->edge:look->paper);
        if(on) out.fillCircle(160,y-y0,3,look->fill);
    }
}

template<class Canvas>
void digits(Canvas &out,Face face,int y0,int rows,bool dots) {
    for(int d=0;d<4;++d) for(int i=0;i<7;++i) {
        if(!(face.digits[d]&(1<<i))) continue;
        const auto &v=scene::crewBars[i];
        if(65+v[3].y<y0 || 65+v[0].y>=y0+rows) continue;
        bar(out,v,scene::origins[d],65-y0);
    }
    colon(out,y0,rows,dots);
}

template<class Canvas>
void field(Canvas &out,int x,const char *text) {
    for(;*text;++text,x+=14) {
        int id=*text==':'?10:*text=='/'?11:*text=='-'?12:*text-'0';
        for(int row=0;row<7;++row) for(int col=0;col<5;++col)
            if(readout::glyphs[id][row] & (16>>col))
                out.fillRect(x+2*col,11+3*row,2,3,look->text);
    }
}

uint16_t iconColor() {
    uint32_t now=millis();
    if(network::state==network::Connected)
        return live::synced.load() && now-live::lastSyncMs<1200 ? look->text : look->good;
    if(network::state==network::Joining || network::state==network::Scanning)
        return (now/400)%2 ? look->busy : look->alt;
    return look->idle;
}

template<class Canvas>
void wifiIcon(Canvas &out,uint16_t color) {
    // The date ends at x=297. The icon occupies its own 17-pixel gutter.
    for(int radius : {4,8}) {
        for(int dx=-radius;dx<=radius;++dx) {
            int dy=(abs(dx)*abs(dx)+radius)/(2*radius);
            out.fillRect(310+dx,25-radius+dy,1,2,color);
        }
    }
    out.fillCircle(310,26,1,color);
}

#ifdef CREW_TOUCH_MENU
// Sits between the time and the date while an alarm is set. Blinks while ringing.
template<class Canvas>
void bell(Canvas &out) {
    if(!settings::now.alarmOn || !live::synced.load() || (alarmclock::ringing && time(nullptr)%2)) return;
    static const uint16_t rows[]={0x010,0x038,0x07c,0x07c,0x07c,0x0fe,0x1ff,0x000,0x038,0x010};
    for(int row=0;row<10;++row) for(int col=0;col<9;++col)
        if(rows[row] & (0x100>>col)) out.fillRect(139+2*col,12+2*row,2,2,look->edge);
}

// A down arrow at the left edge while a newer version is waiting.
template<class Canvas>
void updateMark(Canvas &out) {
    if(!update::waiting.load()) return;
    static const uint16_t rows[]={0x038,0x038,0x038,0x1ff,0x0fe,0x07c,0x038,0x010,0x000,0x1ff};
    for(int row=0;row<10;++row) for(int col=0;col<9;++col)
        if(rows[row] & (0x100>>col)) out.fillRect(2+2*col,12+2*row,2,2,look->good);
}

// The sky and the temperature, between the seconds and the bell.
template<class Canvas>
void weatherMark(Canvas &out) {
    if(!settings::now.weather || !weather::showing()) return;
    const uint16_t *rows=weathermodel::icons[weathermodel::icon(weather::reading.sky,weather::reading.night)];
    for(int row=0;row<10;++row) for(int col=0;col<9;++col)
        if(rows[row] & (0x100>>col)) out.fillRect(68+2*col,12+2*row,2,2,look->edge);
    char degrees[6];
    weathermodel::whole(weather::reading.tenths,settings::now.weather==2,degrees,sizeof(degrees));
    field(out,90,degrees);
    out.drawRect(90+14*int(strlen(degrees))-1,11,5,5,look->text); // The degree sign.
}
#else
template<class Canvas> void bell(Canvas &) {}
template<class Canvas> void updateMark(Canvas &) {}
template<class Canvas> void weatherMark(Canvas &) {}
#endif

// The large digits already give hours and minutes, so the product build
// keeps only the seconds beside the date.
const char *small(const readout::Line &line) {
#ifdef CREW_TOUCH_MENU
    return line.clock+5;
#else
    return line.clock;
#endif
}

// Without Wi-Fi the clock starts with no time. Say how to give it one.
void askForTime() {
#ifdef CREW_TOUCH_MENU
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextSize(2);
    lcd.setTextColor(look->text,look->paper);
    text::say(lcd,"TAP TO SET THE TIME",150,21);
    lcd.setTextDatum(TL_DATUM);
#endif
}

void header(const readout::Line &line) {
    // Reuse the animation strip before drawing any worker bands.
    if(buffered) {
        strip.fillSprite(look->paper);
        field(strip,22,small(line));
        field(strip,162,line.date);
        bell(strip);
        updateMark(strip);
        weatherMark(strip);
        wifiIcon(strip,iconColor());
        strip.pushSprite(0,0);
    } else {
        lcd.fillRect(0,0,320,band,look->paper);
        field(lcd,22,small(line));
        field(lcd,162,line.date);
        bell(lcd);
        updateMark(lcd);
        weatherMark(lcd);
        wifiIcon(lcd,iconColor());
    }
}

void ladder(const crew::Job &j,const crew::Pose &p) {
    if(p.ladder>=p.ground || p.ladder>=top+band || p.ground<top) return;
    int x=j.ladderX();
    for(int side : {-7,7}) box(x+side,p.ladder,2,p.ground-p.ladder,look->rail);
    for(int y=p.ground-5;y>=p.ladder;y-=9) box(x-5,y,12,2,look->rail);
}

void worker(const crew::Pose &p) {
    int x=p.x,y=p.feet;
    const auto &o=*suit;
    if(x<-14 || x>334 || y<top || y-32>=top+band) return;
    for(int s : {-1,1}) {
        int f=y-(p.step*s>0?3:0);
        int leg=x+s*3+(y==p.ground?s*p.step:0);
        box(leg-2,y-9,4,f-y+9,o.legs);
        box(leg-2+(p.direction<0?-1:0),f-2,5,3,o.shoe);
        box(leg-2,f-2,4,1,o.sock);
    }
    y-=p.step==1;
    box(x-6,y-17,12,11,o.line);
    box(x-5,y-17,10,9,o.torso);
    for(int s : {-3,2}) box(x+s,y-16,2,8,o.stripe);
    box(x-5,y-12,10,2,o.belt);
    box(x-5,y-24,10,7,o.line);
    if(o.head==themes::Helmet) {
        // A wide visor inside a round helmet, with a glint on the leading side.
        box(x-6,y-28,12,10,o.hat);
        box(x-4,y-30,8,2,o.hat);
        box(x-4+p.direction,y-26,8,6,o.face);
        box(x+3*p.direction-1,y-25,2,2,o.eye);
        box(x-6,y-19,12,2,o.brim);
    } else {
        box(x-4+p.direction,y-23,8,5,o.face);
        if(o.head==themes::Antenna) {
            // Two lit eyes, a flat head and a short aerial.
            for(int s : {-2,2}) box(x+p.direction+s-1,y-22,2,2,o.eye);
            box(x-5,y-27,10,3,o.hat);
            box(x-1,y-29,2,2,o.brim);
            box(x-2,y-31,4,2,o.shine);
        } else {
            box(x+2*p.direction-1,y-23,2,3,o.eye);
            box(x-5,y-27,10,4,o.hat);
            box(x-3,y-29,6,3,o.hat);
            box(x-1,y-28,2,3,o.shine);
            box(x-6+p.direction,y-25,12,2,o.brim);
        }
    }
    for(int s : {-1,1}) {
        int hand=p.carrying?y-17:(y<p.ground?y-16+s*p.step*4:y-12+s*p.step);
        int end=x+7*s;
        if(s*p.reach>0) {
            end+=p.reach;
            hand=y-19;
        }
        for(int k=0;k<3;++k)
            strip.drawLine(x+4*s,y-16+k-top,end,hand+k-top,o.arm);
        box(end-1,hand,3,3,o.hand);
    }
}

void cargo(const crew::Pose &p) {
    if(!p.carrying || p.load.y+24<top || p.load.y-24>=top+band) return;
    float c=cosf(p.angle),s=sinf(p.angle);
    Point v[6];
    const Point shape[]={{-16,-5},{16,-5},{21,0},{16,4},{-16,4},{-21,0}};
    for(int i=0;i<6;++i) {
        int x=shape[i].x,y=shape[i].y;
        v[i]={p.load.x+int(roundf(c*x-s*y)),p.load.y+int(roundf(s*x+c*y))};
    }
    bar(strip,v,0,-top);
}

void paint(Face face,bool dots,int t) {
    if(!buffered) {
        lcd.fillRect(0,60,320,110,look->paper);
        digits(lcd,face,0,240,dots);
        return;
    }
    int count=t< -crew::lead?0:plan.count;
    for(int i=0;i<count;++i) actors[i]=crew::pose(plan,i,t);
    for(top=40;top<232;top+=band) {
        strip.fillSprite(look->paper);
        digits(strip,face,top,band,dots);
        if(top==200) {
            box(0,225,320,2,look->rail);
            for(int x=0;x<320;x+=16)
                for(int k=0;k<4;++k) box(x+3-k,228+k,8,1,look->hatch);
        }
        for(int i=0;i<count;++i) ladder(plan.jobs[i],actors[i]);
        for(int lane=2;lane>=0;--lane)
            for(int i=0;i<count;++i) if(plan.jobs[i].lane==lane) {
                cargo(actors[i]);
                worker(actors[i]);
            }
        strip.pushSprite(0,top);
    }
}

Face faceAt(time_t epoch) {
    tm local{};
    autozone::localTime(epoch,local);
#ifdef CREW_TOUCH_MENU
    if(settings::now.twelveHour) return scene::format12(local.tm_hour,local.tm_min);
#endif
    return scene::format(local.tm_hour,local.tm_min);
}

// Keep the network and the BOOT button responsive throughout startup.
#ifndef CREW_VERSION
#define CREW_VERSION "v0.6.2-beta"
#endif
constexpr char version[]=CREW_VERSION;
constexpr uint32_t splashMs=10000;
uint32_t started;
bool starting=true;
bool redrawIcon=false, redrawClock=false; // Set when another screen gives the display back.

void startup() {
    started=millis();
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(TFT_WHITE,dark);
    lcd.setTextSize(3);
#ifdef CREW_TOUCH_MENU
    lcd.drawString("TSRS CREW",160,30); // The product build has its own name.
#else
    lcd.drawString("SEGMENT CREW",160,30);
#endif
    lcd.setTextSize(2);
    lcd.setTextColor(green,dark);
    lcd.drawString(version,160,60);
    lcd.drawFastHLine(22,81,276,steel);
    lcd.setTextDatum(TL_DATUM);
}

bool splash() {
    if(!starting) return false;
    uint32_t elapsed=millis()-started;
    if(elapsed>=splashMs) {
        starting=false;
        Serial.printf("Splash %s finished after %u ms, zone source %s\n",version,elapsed,
                      autozone::chosen ? "menu" : clockcfg::timezone ? "JSON" : autozone::active ? "Wi-Fi" : scene::fallbackLog);
        lcd.fillScreen(look->paper);
        paint(scene::format(0,0),true,-crew::lead-1);
        header(readout::Line{});
        if(!live::synced.load()) askForTime();
        return false;
    }
    const bool online=network::state==network::Connected;
    const bool sync=live::synced.load();
    const bool manual=clockcfg::timezone!=nullptr;
    const bool detected=autozone::active!=nullptr;
    const bool pending=online && !autozone::lookup.complete;
    const bool picked=autozone::chosen!=nullptr;
    const char *source=picked ? "Time zone chosen" : manual ? "Time zone from JSON" :
                       detected ? "Time zone from Wi-Fi" :
                       pending ? "Checking Wi-Fi zone" : "Time zone fallback";
    const char *zone=picked ? autozone::chosen->name : manual ? clockcfg::timezone : detected ? autozone::active->name :
                     pending ? scene::fallbackPending : scene::fallbackName;
    const char *wifi=online ? "Wi-Fi connected" : network::state==network::Offline ?
                     "Wi-Fi offline" : "Wi-Fi connecting";
#ifdef CREW_TOUCH_MENU
    const char *time=!sync ? "Waiting for time" : live::manual.load() ? "Time from battery clock" :
                     "Time synchronized";
#else
    const char *time=sync ? "Time synchronized" : "Waiting for time";
#endif
    static const char *last[4]={};
    const char *rows[]={wifi,time,source,zone};
    const int y[]={101,128,165,190};
    const uint16_t colors[]={uint16_t(online?green:yellow),uint16_t(sync?green:yellow),
                            uint16_t(picked||manual||detected?green:yellow),TFT_WHITE};
    lcd.setTextDatum(MC_DATUM);
    for(int i=0;i<4;++i) {
        if(last[i]==rows[i]) continue;
        last[i]=rows[i];
        lcd.fillRect(0,y[i]-10,320,20,dark);
        lcd.setTextColor(colors[i],dark);
#ifdef CREW_TOUCH_MENU
        const char *words=lang::tr(rows[i]);
        lcd.setTextSize(lang::length(words)>26 ? 1 : 2);
        text::draw(lcd,words,160,y[i]);
#else
        lcd.setTextSize(strlen(rows[i])>26 ? 1 : 2);
        char text[52];
        snprintf(text,sizeof(text),"%.51s",rows[i]);
        lcd.drawString(text,160,y[i]);
#endif
    }
    lcd.setTextDatum(TL_DATUM);
    static int previous=0;
    int width=elapsed*276/splashMs;
    if(width>previous) lcd.fillRect(22+previous,218,width-previous,3,green);
    previous=width;
    return true;
}

void tick() {
    tm local{};
    bool second=live::next(network::state==network::Connected,local);
    if(splash()) return;
    static uint16_t lastIcon=0;
    if(redrawIcon) {
        lastIcon=0;
        redrawIcon=false;
    }
    uint16_t color=iconColor();
    if(color!=lastIcon) {
        wifiIcon(lcd,color);
        lastIcon=color;
    }
    if(!live::synced.load()) return;
    static time_t deadline=0, shown=-1;
    static uint32_t last=0, began=0, frames=0;
    timeval tv{};
    gettimeofday(&tv,nullptr);
    time_t minute=tv.tv_sec-tv.tv_sec%60;
    int phase=int(tv.tv_sec%60)*1000+tv.tv_usec/1000;
    bool dots=tv.tv_sec%2==0;
    static time_t prepared=0;
    if(autozone::changed || redrawClock) {
        prepared=deadline=0;
        shown=-1;
        redrawClock=false;
    }
    bool changed=minute!=shown;
    if(second || changed) {
        shown=minute;
        tm here{};
        autozone::localTime(tv.tv_sec,here);
        readout::Line line;
#ifdef CREW_TOUCH_MENU
        line.set(here,settings::now.date,settings::now.twelveHour);
        // A running timer or stopwatch takes the place of the date.
        if(menu::countdown.running)
            timermodel::format(menu::countdown.remaining(millis()),line.date,sizeof(line.date));
        else if(menu::stopwatch.state!=timermodel::Stopwatch::Idle)
            timermodel::format(menu::stopwatch.elapsed(millis()),line.date,sizeof(line.date));
#else
        line.set(here);
#endif
        header(line);
        if(changed) Serial.printf("Time local %s %s\n",line.clock,line.date);
    }
    // Schedule by epoch minute, including DST jumps. Discard obsolete work
    // immediately if a time correction moves outside this job's window.
    constexpr int normalStart=60000-crew::boundary;
    if(buffered && phase>=normalStart-crew::lead && prepared!=minute+60) {
        prepared=minute+60;
        plan.make(faceAt(minute),faceAt(prepared),esp_random());
    }
    bool approaching=buffered && prepared==minute+60 && phase>=normalStart+plan.first;
    bool active=approaching || (buffered && deadline==minute && phase+crew::boundary<plan.finish);
    time_t due=approaching?minute+60:minute;
    if(active) {
        bool start=deadline!=due;
        if(start) {
            deadline=due;

            frames=0;
            began=millis();
            Serial.printf("Segment Crew workers=%d reused=%d incoming=%d surplus=%d ladderPasses=%d\n",
                          plan.count,plan.pairs,plan.additions-plan.pairs,
                          plan.count-plan.additions-plan.pairs,plan.passes);
        }
        if(!start && !changed && millis()-last<55) return;
        last=millis();
        int t=approaching?phase-normalStart:phase+crew::boundary;
        paint(plan.stationary(t),dots,t);
        ++frames;
    } else if(changed || deadline) {
        if(deadline) {
            Serial.printf("Segment Crew settled frames=%u ms=%u heap=%u\n",
                          frames,millis()-began,ESP.getFreeHeap());
        }
        deadline=0;
        paint(faceAt(minute),dots,-crew::lead-1);
    } else if(second) {
        colon(lcd,0,240,dots);
    }
}

#ifdef CREW_TOUCH_MENU
// The menu drew over everything. Put back the idle screen and let tick()
// rebuild the time with the new choices.
#ifdef CREW_NO_BLE
// Holding BOOT for two seconds opens Wi-Fi setup, as it opened Bluetooth setup.
void setupButton() {
    static uint32_t pressed=0;
    if(digitalRead(CREW_SETUP_BUTTON)==HIGH) pressed=0;
    else if(!pressed) pressed=millis() | 1;
    else if(millis()-pressed>=2000 && !alarmclock::ringing && portal::request()) ESP.restart();
}
#endif

void applyLook() {
    look=&themes::palettes[settings::now.theme];
    suit=&themes::outfits[settings::now.crew];
}

// Shown on the menu's second page: the background, a clock bar and three
// workers in the chosen colours.
void previewLook(TFT_eSPI &screen) {
    applyLook();
    screen.fillRect(0,121,320,78,look->paper);
    if(!buffered) return;
    top=1000;
    strip.fillSprite(look->paper);
    bar(strip,scene::crewBars[0],16,10);
    bar(strip,scene::crewBars[0],252,10);
    box(72,top+30,176,2,look->rail);
    const int feet=top+30;
    worker(crew::Pose{104,feet,feet,feet,1,0,false,{0,0},0,0});
    worker(crew::Pose{160,feet,feet,feet,1,1,false,{0,0},0,0});
    worker(crew::Pose{216,feet,feet,feet,-1,-1,false,{0,0},0,6});
    strip.pushSprite(0,144);
}

#ifdef CREW_TOUCH_MENU
// Shown while the alarm rings with snooze on: the left half snoozes, the
// right half stops. The countdown timer has the whole screen as its STOP.
void ringing() {
    lcd.fillScreen(menu::paper);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(TFT_WHITE,menu::paper);
    lcd.setTextSize(3);
    if(alarmclock::timerRing) {
        text::say(lcd,"TIMER",160,36);
        lcd.setTextSize(5);
        lcd.setTextColor(menu::accent,menu::paper);
        char span[12];
        timermodel::format(settings::now.timerMinutes*60u,span,sizeof(span));
        lcd.drawString(span,160,92);
        lcd.fillRoundRect(10,140,300,90,8,menu::accent);
        lcd.setTextSize(3);
        lcd.setTextColor(menu::button,menu::accent);
        text::say(lcd,"STOP",160,185);
        lcd.setTextDatum(TL_DATUM);
        return;
    }
    text::say(lcd,"ALARM",160,36);
    lcd.setTextSize(5);
    lcd.setTextColor(menu::accent,menu::paper);
    char time[12];
    const int hour=settings::now.alarmHour, minute=settings::now.alarmMinute;
    if(settings::now.twelveHour) snprintf(time,sizeof(time),"%d:%02d %s",hour%12 ? hour%12 : 12,minute,hour<12 ? "AM" : "PM");
    else snprintf(time,sizeof(time),"%02d:%02d",hour,minute);
    lcd.drawString(time,160,92);
    lcd.setTextSize(3);
    lcd.drawRoundRect(10,140,145,90,8,menu::accent);
    text::say(lcd,"SNOOZE",82,175);
    lcd.setTextSize(2);
    lcd.drawString(menu::value(settings::now,menu::AlarmSnooze),82,207);
    lcd.fillRoundRect(165,140,145,90,8,menu::accent);
    lcd.setTextSize(3);
    lcd.setTextColor(menu::button,menu::accent);
    text::say(lcd,"STOP",237,185);
    lcd.setTextDatum(TL_DATUM);
}
#endif

void restoreClock() {
    applyLook();
    lcd.fillScreen(look->paper);
    if(!live::synced.load()) {
        paint(scene::format(0,0),true,-crew::lead-1);
        header(readout::Line{});
        askForTime();
    }
    redrawIcon=redrawClock=true;
}
#endif
}

void setup() {
    Serial.begin(115200);
#ifdef CREW_UPDATE_TEST_CRASH
    Serial.printf("Bench crash build in %s: stopping before confirmation\n",
                  esp_ota_get_running_partition()->label);
    delay(200);
    abort();
#endif
#ifdef CYD_AUTO_PANEL
    panelid::detect();
    lcd.init();
    panelid::init(lcd);
    lcd.setRotation(PANEL_ROTATION);
    panelid::rotate(lcd);
    Serial.printf("Panel %s detected, RDDID miso=%08x mosi=%08x\n",panelid::name(),
                  panelid::rawMiso,panelid::rawMosi);
#else
    lcd.init();
    lcd.setRotation(PANEL_ROTATION);
#endif
#ifdef CREW_TOUCH_CALIBRATE
    touch::begin();
    touch::calibrate(lcd);
#endif
    lcd.fillScreen(dark);
#ifdef CREW_NO_BLE
    phone::load(); // Saved networks. Bluetooth setup is not in this build.
#else
    if(phone::load()) {
        phone::begin(lcd);
        return;
    }
#endif
#ifdef CREW_TOUCH_MENU
    // A clock with no network offers setup at once, unless its owner chose
    // to run without Wi-Fi. That choice is made by tapping the setup screen.
#ifdef CREW_BENCH_NO_WIFI
    const bool unconfigured=true; // Bench: behave as a clock that was never given a network.
#else
    const bool unconfigured=!phone::profiles.count && !known::count;
#endif
    settings::load(); // The setup screen speaks the chosen language.
    const bool asked=portal::requested();
    if(asked || (unconfigured && !portal::offline())) {
#ifndef CREW_NO_BLE
        esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);
#endif
        portal::begin(lcd,true,unconfigured && !asked);
        return;
    }
#endif
    pinMode(CREW_SETUP_BUTTON,INPUT_PULLUP);
#ifndef CREW_NO_BLE
    phone::screen=&lcd;
    esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);
#endif
    buffered=strip.createSprite(320,band)!=nullptr;
    startup();
#ifdef CYD_AUTO_PANEL
    Serial.printf("TSRS Crew %s %s strip=%s\n",version,panelid::name(),buffered?"ready":"fallback");
#else
    Serial.printf("Segment Crew BLE-capable " PANEL_NAME " strip=%s\n",buffered?"ready":"fallback");
#endif
#ifdef CREW_AUTO_LIGHT
    backlight::begin();
#endif
#ifdef CREW_TOUCH_MENU
    settings::load();
    menu::loadZone();
    menu::loadClock();
    rtc::begin();
    applyLook();
    menu::preview=previewLook;
    touch::begin();
    touchsetup::load();
    alarmclock::begin();
    menu::about=update::running=weather::version=version;
    Serial.printf("Running from %s, updates %s\n",esp_ota_get_running_partition()->label,
                  !update::source ? "off" : updatekey::size ? "signed" : "unsigned");
#endif
    reportHeap();
#ifdef CREW_BENCH_NO_WIFI
    Serial.println("Bench build: saved networks ignored");
#else
    network::start(&phone::profiles);
#endif
}

void loop() {
#ifndef CREW_NO_BLE
    if(phone::active) {
        phone::tick();
        delay(10);
        return;
    }
#endif
#ifdef CREW_TOUCH_MENU
    if(portal::active) {
        portal::tick();
        delay(2);
        return;
    }
#endif
#ifdef CREW_NO_BLE
    setupButton();
#else
    phone::button();
#endif
    usbwifi::tick();
    network::tick(millis());
#ifdef CREW_AUTO_LIGHT
    backlight::tick(millis());
#endif
#ifdef CREW_TOUCH_MENU
    menu::keepClock(millis());
    rtc::tick(millis());
    if(menu::countdown.finished(millis())) alarmclock::timeUp(millis());
    alarmclock::tick(millis());
    update::confirm(network::state==network::Connected && live::synced.load());
    update::watch(millis(),network::state==network::Connected && live::synced.load() &&
                           !starting && !update::active);
    menu::updateWaiting=update::waiting.load();
    {
        // The weather follows the chosen city, or else where the network placed the clock.
        const weathermodel::Place network{autozone::spot.lat,autozone::spot.lon,autozone::spot.known};
        const weathermodel::Place where=menu::placeOf(menu::zoneChoice,network);
        weather::tick(millis(),network::state==network::Connected && live::synced.load() && !starting,
                      settings::now.weather!=0,where,int(time(nullptr)/60%60));
        static uint32_t told=0;
        if(millis()-told>=1000) {
            told=millis();
            if(!settings::now.weather || !weather::contact) snprintf(menu::weatherNow,sizeof(menu::weatherNow),"--");
            else if(!where.known) snprintf(menu::weatherNow,sizeof(menu::weatherNow),"No place");
            else if(!weather::showing()) snprintf(menu::weatherNow,sizeof(menu::weatherNow),"Waiting");
            else {
                char degrees[6];
                weathermodel::whole(weather::reading.tenths,settings::now.weather==2,degrees,sizeof(degrees));
                snprintf(menu::weatherNow,sizeof(menu::weatherNow),"%s %c",degrees,settings::now.weather==2 ? 'F' : 'C');
            }
        }
    }
#ifdef CREW_UPDATE_TEST_AUTO
    // Bench only: open the update screen once time is set and accept any offer.
    static bool tried=false;
    if(!tried && !starting && live::synced.load() && network::state==network::Connected) {
        tried=true;
        update::begin(lcd,true);
    }
    if(update::phase.load()==update::Offered) {
        update::phase=update::Installing;
        if(!update::run(update::install)) update::fail("Out of memory");
    }
#endif
    // A ringing alarm lights the screen. So does anything else that must be read.
    night::tick(millis(),starting || menu::open || update::active || alarmclock::ringing);
    backlight::mode=alarmclock::ringing ? 1 : night::light(settings::now.light);
    if(update::active) {
        if(!update::tick(lcd,millis())) restoreClock();
        delay(3);
        return;
    }
    // A finger held on the screen for ten seconds starts touch calibration,
    // wherever the clock thinks the finger is.
    if(!alarmclock::ringing && !starting && touch::heldFor(millis())>=touchsetup::holdMs) {
        if(menu::open) menu::close(lcd);
        touchsetup::run(lcd);
        restoreClock();
        return;
    }
    // A ringing alarm takes the screen when it offers snooze. Otherwise the
    // next tap or BOOT press only stops it.
    static bool ringScreen=false;
    if(ringScreen && !alarmclock::ringing) {
        ringScreen=false;
        restoreClock();
    }
    if(alarmclock::ringing) {
        if((settings::now.alarmSnooze || alarmclock::timerRing) && !starting && !ringScreen) {
            if(menu::open) menu::close(lcd);
            ringing();
            ringScreen=true;
        }
        const touch::Tap tap=touch::poll(millis());
        if(alarmclock::timerRing) {
            // Stopping the timer leaves a snoozed alarm to ring later.
            if(tap.fresh || digitalRead(CREW_SETUP_BUTTON)==LOW) alarmclock::stop();
        } else if(digitalRead(CREW_SETUP_BUTTON)==LOW) alarmclock::dismiss();
        else if(tap.fresh) {
            if(ringScreen && alarmmodel::answer(tap.at.x,settings::now.alarmSnooze)==alarmmodel::Snooze)
                alarmclock::snooze(millis());
            else alarmclock::dismiss();
        }
        if(menu::open || ringScreen) {
            delay(3);
            return;
        }
    } else if(night::asleep()) {
        // The screen is off for the night: the first touch only lights it.
        if(touch::poll(millis()).fresh) night::wake(millis());
    } else switch(menu::tick(lcd,millis(),!starting)) {
    case menu::Open:
        delay(3);
        return;
    case menu::JustClosed:
        restoreClock();
        break;
    case menu::WantsTouch:
        touchsetup::run(lcd);
        restoreClock();
        break;
    case menu::WantsUpdate:
        applyLook();
        update::begin(lcd,network::state==network::Connected);
        return;
    default:
        break;
    }
#endif
    tick();
    delay(3);
}
#endif
