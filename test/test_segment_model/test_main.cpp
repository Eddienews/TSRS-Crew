#include "../../src/UsbWifi.hpp"
#include <unity.h>
#include "ClockFace.hpp"
#include "Demo.hpp"
#include "Crew.hpp"
#include "Readout.hpp"
#include "Zones.hpp"
#include "Brightness.hpp"
#include "MenuModel.hpp"
#include "PortalModel.hpp"
#include "AlarmModel.hpp"
#include "UpdateModel.hpp"
#include "RtcModel.hpp"
#include "NightModel.hpp"
#include <stdlib.h>
#include <stddef.h>
#include <initializer_list>
using namespace scene;

void setUp() {}
void tearDown() {}

void digits() {
    const Mask expected[] = {63,6,91,79,102,109,125,7,127,111};
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected,masks,10);
    const Mask zero[] = {63,63,63,63}, early[] = {63,6,63,109}, late[] = {91,79,109,111};
    TEST_ASSERT_EQUAL_UINT8_ARRAY(zero,format(0,0).digits,4);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(early,format(1,5).digits,4);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(late,format(23,59).digits,4);
}

void transitions() {
    for (Mask a : masks) for (Mask b : masks) {
        auto change = diff(a,b);
        TEST_ASSERT_EQUAL(b,(a & ~change.removed) | change.added);
        TEST_ASSERT_EQUAL(a & b,change.unchanged);
        TEST_ASSERT_EQUAL(a ^ b,change.removed | change.added);
        TEST_ASSERT_EQUAL(0,(change.removed & b) | (change.added & a));
    }
    TEST_ASSERT_EQUAL(1<<E,diff(masks[8],masks[9]).removed);
    TEST_ASSERT_EQUAL(4,diff(masks[1],masks[2]).removed);
    TEST_ASSERT_EQUAL(89,diff(masks[1],masks[2]).added);
}

void rollover(Face oldFace, Face next, Face removed, Face added) {
    for (int i=0;i<4;++i) {
        auto change = diff(oldFace.digits[i],next.digits[i]);
        TEST_ASSERT_EQUAL(removed.digits[i],change.removed);
        TEST_ASSERT_EQUAL(added.digits[i],change.added);
    }
}

void rollovers() {
    rollover(format(9,59),format(10,0),{{57,64,64,64}},{{0,16,18,16}});
    rollover(format(23,59),format(0,0),{{64,64,64,64}},{{36,48,18,16}});
}

void geometry() {
    Scene face(format(0,0));
    for (unsigned d=0;d<4;++d) for (unsigned i=0;i<7;++i) {
        auto &piece = face.pieces[d][i];
        TEST_ASSERT_EQUAL(d,piece.digit);
        TEST_ASSERT_EQUAL(i,piece.id);
        TEST_ASSERT_EQUAL(i!=G,piece.visible);
        for (unsigned j=0;j<6;++j) {
            auto p = piece.vertex(j);
            TEST_ASSERT_TRUE(p.x>=22 && p.x<=298 && p.y>=65 && p.y<=165);
        }
    }
    face.pieces[0][A].offset = {3,-2};
    TEST_ASSERT_EQUAL(34,face.pieces[0][A].vertex(0).x);
    TEST_ASSERT_EQUAL(63,face.pieces[0][A].vertex(0).y);
    TEST_ASSERT_EQUAL(91,face.pieces[1][A].vertex(0).x);
}

void liveReading() {
    tm fake{};
    for (int second=0; second<86400; ++second) {
        fake.tm_hour = second / 3600;
        fake.tm_min = second / 60 % 60;
        fake.tm_sec = second % 60;
        auto result = reading(fake);
        auto expected = format(fake.tm_hour,fake.tm_min);
        TEST_ASSERT_EQUAL_UINT8_ARRAY(expected.digits,result.face.digits,4);
        TEST_ASSERT_EQUAL(second%2==0,result.dots);
    }
}

void slimmerBars() {
    Scene face(format(8,8));
    for (auto &digit : face.pieces) for (auto &piece : digit) {
        const bool horizontal = piece.id==A || piece.id==D || piece.id==G;
        int low=320, high=0;
        for (unsigned i=0;i<6;++i) {
            auto p = piece.vertex(i,true);
            int v = horizontal ? p.y : p.x;
            if (v<low) low=v;
            if (v>high) high=v;
        }
        TEST_ASSERT_EQUAL(11,high-low);
    }
}

#ifndef _WIN32
void sydneyChange(time_t epoch, int before, int after) {
    tm local{};
    time_t prior=epoch-1;
    localtime_r(&prior,&local);
    TEST_ASSERT_EQUAL(before,local.tm_hour);
    TEST_ASSERT_EQUAL(59,local.tm_min);
    TEST_ASSERT_FALSE(reading(local).dots);
    localtime_r(&epoch,&local);
    TEST_ASSERT_EQUAL(after,local.tm_hour);
    TEST_ASSERT_EQUAL(0,local.tm_min);
    TEST_ASSERT_TRUE(reading(local).dots);
}

void daylightSaving() {
    setenv("TZ",sydney,1);
    tzset();
    sydneyChange(1775318400,2,2); // April 2026, 02:59:59 AEDT to 02:00 AEST.
    sydneyChange(1791043200,1,3); // October 2026, 01:59:59 AEST to 03:00 AEDT.
}
#endif

void ladderDemo() {
    auto pickup = demo::pose(7000);
    TEST_ASSERT_TRUE(pickup.carrying);
    TEST_ASSERT_EQUAL(0,pickup.offset.x);
    TEST_ASSERT_EQUAL(0,pickup.offset.y);
    TEST_ASSERT_EQUAL(156,pickup.feet);
    TEST_ASSERT_EQUAL_FLOAT(1,pickup.lift);
    for (unsigned t=0;t<demo::period;t+=50) {
        auto p = demo::pose(t);
        TEST_ASSERT_EQUAL(t>=7000,p.carrying);
        if (p.feet<215) TEST_ASSERT_EQUAL_FLOAT(1,p.lift);
        if (t>=12600) TEST_ASSERT_TRUE(246+p.offset.x>=320);
    }
    TEST_ASSERT_EQUAL(masks[9],demo::start.digits[3] & ~demo::change.removed);
    TEST_ASSERT_FALSE(demo::pose(demo::period).carrying);
}

void checkShift(Face oldTime,Face nextTime,unsigned seed) {
    crew::Plan plan;
    plan.make(oldTime,nextTime,seed);
    auto initial=plan.stationary(0);
    auto target=plan.stationary(crew::boundary);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(oldTime.digits,initial.digits,4);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(nextTime.digits,target.digits,4);
    int removed=0,added=0;
    Mask assigned[4]={};
    for(int i=0;i<plan.count;++i) {
        const auto &j=plan.jobs[i];
        int bit=1<<j.id();
        TEST_ASSERT_FALSE(assigned[j.digit()]&bit);
        assigned[j.digit()]|=bit;
        TEST_ASSERT_EQUAL(j.install,bool(nextTime.digits[j.digit()]&bit));
        if(j.install) ++added; else ++removed;
        if(j.mate>=0) {
            const auto &mate=plan.jobs[j.mate];
            TEST_ASSERT_EQUAL(i,mate.mate);
            TEST_ASSERT_TRUE(j.install!=mate.install);
            auto a=crew::pose(plan,i,7000), b=crew::pose(plan,j.mate,7000);
            TEST_ASSERT_EQUAL(a.load.x,b.load.x);
            TEST_ASSERT_EQUAL(a.load.y,b.load.y);
            TEST_ASSERT_EQUAL(j.install,a.carrying);
        }
        TEST_ASSERT_TRUE(j.delay>=plan.first && j.delay<j.arrival);
        TEST_ASSERT_TRUE(j.arrival<=j.latestArrival());
        if(j.passY) {
            auto a=crew::pose(plan,i,crew::exchange);
            auto b=crew::pose(plan,j.mate,crew::exchange);
            TEST_ASSERT_TRUE(a.feet<a.ground && a.ladder<a.feet);
            TEST_ASSERT_EQUAL(a.feet,b.feet);
            TEST_ASSERT_EQUAL(24,abs(a.x-b.x));
            TEST_ASSERT_EQUAL(a.load.x,a.x+7*a.direction+a.reach);
            TEST_ASSERT_EQUAL(j.passY,a.load.y);
            TEST_ASSERT_EQUAL_FLOAT(0,a.angle);
            TEST_ASSERT_EQUAL(a.carrying,crew::pose(plan,j.mate,crew::exchange-1).carrying);
        }
        auto entering=crew::pose(plan,i,plan.first);
        TEST_ASSERT_EQUAL(j.install && j.mate<0,entering.carrying);
        TEST_ASSERT_TRUE(entering.x<0 || entering.x>=320);
        auto leaving=crew::pose(plan,i,plan.finish);
        TEST_ASSERT_EQUAL(!j.install && j.mate<0,leaving.carrying);
        TEST_ASSERT_TRUE(leaving.x<0 || leaving.x>=320);
    }
    for(int d=0;d<4;++d)
        TEST_ASSERT_EQUAL(oldTime.digits[d]^nextTime.digits[d],assigned[d]);
    TEST_ASSERT_EQUAL(added<removed?added:removed,plan.pairs);
    TEST_ASSERT_EQUAL(added,plan.additions);
    // Stock on the clock and in hands is conserved, even at handoff.
    int stock=added-plan.pairs;
    for(auto m:oldTime.digits) stock+=__builtin_popcount(m);
    for(int t : {0,3999,4000,5399,5400,6999,7000,9999,10000,12000,plan.finish-1}) {
        int bars=0;
        auto fixed=plan.stationary(t);
        for(auto m:fixed.digits) bars+=__builtin_popcount(m);
        for(int i=0;i<plan.count;++i) bars+=crew::pose(plan,i,t).carrying;
        TEST_ASSERT_EQUAL(stock,bars);
    }
}

void everyMinute() {
    for(int m=0;m<1440;++m) {
        int n=(m+1)%1440;
        checkShift(format(m/60,m%60),format(n/60,n%60),m);
    }
}

void staggeredExits() {
    for(int m=0;m<1440;++m) {
        int n=(m+1)%1440;
        crew::Plan p;
        p.make(format(m/60,m%60),format(n/60,n%60),m*9943u);
        for(int i=0;i<p.count;++i) {
            const auto &a=p.jobs[i];
            TEST_ASSERT_TRUE(a.leave>=crew::firstExit && a.clearAt()<=p.finish);
            TEST_ASSERT_EQUAL(a.base,crew::pose(p,i,a.leave).x);
            TEST_ASSERT_EQUAL(a.exitX,crew::pose(p,i,a.clearAt()).x);
            for(int k=0;k<i;++k) {
                const auto &b=p.jobs[k];
                TEST_ASSERT_TRUE(abs(a.leave-b.leave)>=(a.exitX==b.exitX?600:300));
                int start=a.leave>b.leave?a.leave:b.leave;
                for(int t=start;t<a.clearAt() && t<b.clearAt();t+=50) {
                    int x=crew::pose(p,i,t).x, y=crew::pose(p,k,t).x;
                    TEST_ASSERT_TRUE(abs(x-y)>=16);
                }
            }
        }
    }
}

void crowdedEntrances() {
    int busy=0, close=0;
    for(int m=0;m<1440;++m) {
        int n=(m+1)%1440;
        crew::Plan plan;
        plan.make(format(m/60,m%60),format(n/60,n%60),m*9943u);
        if(plan.count<=5) continue;
        ++busy;
        TEST_ASSERT_EQUAL(-crew::lead,plan.first);
        for(int i=0;i<plan.count;++i) for(int k=0;k<i;++k) {
            auto &a=plan.jobs[i], &b=plan.jobs[k];
            if(a.edge==b.edge) TEST_ASSERT_TRUE(abs(a.delay-b.delay)>=500);
            for(int t=plan.first;t<a.arrival && t<b.arrival;t+=50) {
                int x=a.walkX(t),y=b.walkX(t);
                if(x>=0 && x<320 && y>=0 && y<320 && abs(x-y)<16) ++close;
            }
        }
    }
    TEST_ASSERT_EQUAL(72,busy);
    TEST_ASSERT_TRUE(close<busy);
}

void ladderTransfers() {
    crew::Plan p;
    p.make(format(14,22),format(14,23),7);
    TEST_ASSERT_EQUAL(1,p.passes);
    TEST_ASSERT_EQUAL(2,p.count);
    p.make(format(9,59),format(10,0),73);
    TEST_ASSERT_TRUE(p.passes>0 && p.pairs>p.passes);
}

void clockCorrections() {
    checkShift(format(1,59),format(3,0),42);
    checkShift(format(2,59),format(2,0),43);
    checkShift(format(9,59),format(10,0),44);
    checkShift(format(23,59),format(0,0),45);
    checkShift(format(12,30),format(12,30),46);
}

void outlinedClock() {
    for(int h=0;h<24;++h) for(int m=0;m<10;++m) {
        Face f=format(h,m);
        TEST_ASSERT_EQUAL(0x3f,f.digits[2]);
        TEST_ASSERT_EQUAL(masks[m],f.digits[3]);
    }
    for(int id=0;id<7;++id) {
        int low=320,high=0;
        for(auto v:crewBars[id]) {
            int n=(id==A || id==D || id==G)?v.y:v.x;
            if(n<low) low=n;
            if(n>high) high=n;
        }
        TEST_ASSERT_EQUAL(9,high-low);
    }
}

void headerFormat() {
    readout::Line line;
    TEST_ASSERT_EQUAL_STRING("--:--:--",line.clock);
    TEST_ASSERT_EQUAL_STRING("--/--/----",line.date);
    tm t{};
    t.tm_year=124;
    t.tm_mon=1;
    t.tm_mday=29;
    t.tm_hour=3;
    t.tm_min=5;
    t.tm_sec=7;
    line.set(t);
    TEST_ASSERT_EQUAL_STRING("03:05:07",line.clock);
    TEST_ASSERT_EQUAL_STRING("29/02/2024",line.date);
    t.tm_mon=11;
    t.tm_mday=31;
    t.tm_hour=23;
    t.tm_min=59;
    t.tm_sec=59;
    line.set(t);
    TEST_ASSERT_EQUAL_STRING("23:59:59",line.clock);
    TEST_ASSERT_EQUAL_STRING("31/12/2024",line.date);
    ++t.tm_sec;
    t.tm_isdst=-1;
    mktime(&t);
    line.set(t);
    TEST_ASSERT_EQUAL_STRING("00:00:00",line.clock);
    TEST_ASSERT_EQUAL_STRING("01/01/2025",line.date);
}

void automaticOffsets() {
    TEST_ASSERT_NULL(zones::find("Australia/Unknown"));
    TEST_ASSERT_NULL(zones::find(nullptr));
    const auto syd=zones::find("Australia/Sydney");
    TEST_ASSERT_NOT_NULL(syd);
    TEST_ASSERT_EQUAL(39600,zones::offset(*syd,1775318399));
    TEST_ASSERT_EQUAL(36000,zones::offset(*syd,1775318400));
    TEST_ASSERT_EQUAL(36000,zones::offset(*syd,1791043199));
    TEST_ASSERT_EQUAL(39600,zones::offset(*syd,1791043200));
    TEST_ASSERT_EQUAL(36000,zones::offset(*zones::find("Australia/Brisbane"),1791043200));
    TEST_ASSERT_EQUAL(20700,zones::offset(*zones::find("Asia/Kathmandu"),1791043200));
    TEST_ASSERT_EQUAL(-18000,zones::offset(*zones::find("America/New_York"),1772953199));
    TEST_ASSERT_EQUAL(-14400,zones::offset(*zones::find("America/New_York"),1772953200));
}

void zoneMenu() {
    using namespace menu;
    Settings s;
    TEST_ASSERT_EQUAL_STRING("ZONE",titles[zonePage]);
    TEST_ASSERT_EQUAL_STRING("SYSTEM",titles[pages-1]);
    TEST_ASSERT_EQUAL(ZonePick,hit(160,40,zonePage));
    TEST_ASSERT_EQUAL(ZoneOffset,hit(160,80,zonePage));
    TEST_ASSERT_EQUAL(ZoneSource,hit(160,120,zonePage));
    TEST_ASSERT_TRUE(stepper(ZonePick));
    TEST_ASSERT_FALSE(stepper(ZoneOffset));
    // The whole row is the control: left half back, right half on.
    TEST_ASSERT_EQUAL(-1,direction(ZonePick,wideMinusX));
    TEST_ASSERT_EQUAL(-1,direction(ZonePick,159));
    TEST_ASSERT_EQUAL(1,direction(ZonePick,160));
    TEST_ASSERT_EQUAL(1,direction(ZonePick,widePlusX));
    TEST_ASSERT_EQUAL(0,direction(AlarmHour,100));
    // Automatic first, then every city, wrapping both ways.
    zoneChoice=0;
    TEST_ASSERT_EQUAL_STRING("Automatic",value(s,ZonePick));
    advance(s,ZonePick,1);
    TEST_ASSERT_EQUAL_STRING("Honolulu",value(s,ZonePick));
    advance(s,ZonePick,-1);
    advance(s,ZonePick,-1);
    TEST_ASSERT_EQUAL(cityCount,zoneChoice);
    TEST_ASSERT_EQUAL_STRING("Auckland",value(s,ZonePick));
    advance(s,ZonePick,1);
    TEST_ASSERT_EQUAL(0,zoneChoice);
    // Every city is in the zone table, fits the row, and the list runs west
    // to east (measured in January 2027).
    int last=-24*3600;
    for(const City &city : cities) {
        const zones::Zone *zone=zones::find(city.zone);
        TEST_ASSERT_NOT_NULL_MESSAGE(zone,city.zone);
        TEST_ASSERT_TRUE_MESSAGE(strlen(city.label)<=14,city.label);
        TEST_ASSERT_TRUE_MESSAGE(strlen(city.zone)<40,city.zone);
        const int offset=zones::offset(*zone,1800000000);
        TEST_ASSERT_TRUE_MESSAGE(offset>=last,city.label);
        last=offset;
    }
    // Daylight saving comes from the table, with no network.
    const zones::Zone *paris=zones::find("Europe/Paris");
    TEST_ASSERT_EQUAL(3600,zones::offset(*paris,1800000000));  // January 2027
    TEST_ASSERT_EQUAL(7200,zones::offset(*paris,1815000000));  // July 2027
    offsetText(-18000);
    TEST_ASSERT_EQUAL_STRING("UTC-05:00",value(s,ZoneOffset));
    offsetText(20700);
    TEST_ASSERT_EQUAL_STRING("UTC+05:45",value(s,ZoneOffset));
    offsetText(0);
    TEST_ASSERT_EQUAL_STRING("UTC+00:00",value(s,ZoneOffset));
    zoneFrom=ZoneChosen;
    TEST_ASSERT_EQUAL_STRING("Chosen",value(s,ZoneSource));
    zoneFrom=ZoneWifi;
    TEST_ASSERT_EQUAL_STRING("Wi-Fi",value(s,ZoneSource));
    zoneChoice=0;
}

void nightMode() {
    using namespace menu;
    using namespace nightmodel;
    // 22:00 to 07:00 passes midnight.
    TEST_ASSERT_FALSE(within(21,22,7));
    TEST_ASSERT_TRUE(within(22,22,7));
    TEST_ASSERT_TRUE(within(0,22,7));
    TEST_ASSERT_TRUE(within(6,22,7));
    TEST_ASSERT_FALSE(within(7,22,7));
    TEST_ASSERT_FALSE(within(12,22,7));
    // A span inside one day, and no span at all.
    TEST_ASSERT_TRUE(within(13,13,15));
    TEST_ASSERT_TRUE(within(14,13,15));
    TEST_ASSERT_FALSE(within(15,13,15));
    TEST_ASSERT_FALSE(within(3,8,8));
    TEST_ASSERT_FALSE(within(8,8,8));
    // Outside the hours, or switched off, the owner's Light choice stands.
    for(uint8_t chosen=0;chosen<3;++chosen) {
        TEST_ASSERT_EQUAL(chosen,light(chosen,Dim,false,false));
        TEST_ASSERT_EQUAL(chosen,light(chosen,Dark,false,true));
        TEST_ASSERT_EQUAL(chosen,light(chosen,Off,true,false));
        TEST_ASSERT_EQUAL(2,light(chosen,Dim,true,false));
        TEST_ASSERT_EQUAL(3,light(chosen,Dark,true,false));
        TEST_ASSERT_EQUAL(2,light(chosen,Dark,true,true)); // Touched: dim, not bright.
    }
    // The menu page.
    Settings s;
    TEST_ASSERT_EQUAL_STRING("NIGHT",titles[nightPage]);
    TEST_ASSERT_EQUAL(NightMode,hit(160,40,nightPage));
    TEST_ASSERT_EQUAL(NightFrom,hit(160,80,nightPage));
    TEST_ASSERT_EQUAL(NightUntil,hit(160,120,nightPage));
    TEST_ASSERT_EQUAL_STRING("Normal",value(s,NightMode));
    TEST_ASSERT_EQUAL_STRING("22",value(s,NightFrom));
    TEST_ASSERT_EQUAL_STRING("07",value(s,NightUntil));
    advance(s,NightMode);
    TEST_ASSERT_EQUAL_STRING("Dim",value(s,NightMode));
    advance(s,NightMode);
    TEST_ASSERT_EQUAL_STRING("Off",value(s,NightMode));
    advance(s,NightMode);
    TEST_ASSERT_EQUAL(0,s.night);
    TEST_ASSERT_TRUE(stepper(NightFrom));
    TEST_ASSERT_TRUE(stepper(NightUntil));
    TEST_ASSERT_FALSE(stepper(NightMode));
    advance(s,NightFrom,1);
    advance(s,NightFrom,1);
    TEST_ASSERT_EQUAL(0,s.nightFrom);
    advance(s,NightUntil,-1);
    TEST_ASSERT_EQUAL(6,s.nightUntil);
    s.twelveHour=1;
    TEST_ASSERT_EQUAL_STRING("12 AM",value(s,NightFrom));
    TEST_ASSERT_TRUE(valid(s));
    Settings other=s;
    other.nightUntil=5;
    TEST_ASSERT_FALSE(same(s,other));
    other.nightUntil=24;
    TEST_ASSERT_FALSE(valid(other));
    // Records saved by earlier releases are eight bytes and keep loading.
    TEST_ASSERT_EQUAL(8,offsetof(Settings,night));
}

void alarmDaysAndSnooze() {
    using namespace menu;
    using namespace alarmmodel;
    Settings s;
    TEST_ASSERT_EQUAL_STRING("RING",titles[ringPage]);
    TEST_ASSERT_EQUAL(AlarmDays,hit(160,40,ringPage));
    TEST_ASSERT_EQUAL(AlarmSnooze,hit(160,80,ringPage));
    TEST_ASSERT_EQUAL_STRING("Every day",value(s,AlarmDays));
    TEST_ASSERT_EQUAL_STRING("5 min",value(s,AlarmSnooze));
    advance(s,AlarmDays);
    TEST_ASSERT_EQUAL_STRING("Mon-Fri",value(s,AlarmDays));
    advance(s,AlarmDays);
    TEST_ASSERT_EQUAL_STRING("Sat-Sun",value(s,AlarmDays));
    advance(s,AlarmDays);
    TEST_ASSERT_EQUAL(0,s.alarmDays);
    advance(s,AlarmSnooze);
    TEST_ASSERT_EQUAL_STRING("10 min",value(s,AlarmSnooze));
    advance(s,AlarmSnooze);
    TEST_ASSERT_EQUAL_STRING("Off",value(s,AlarmSnooze));
    TEST_ASSERT_TRUE(valid(s));
    Settings bad=s;
    bad.alarmDays=3;
    TEST_ASSERT_FALSE(valid(bad));
    // Sunday is 0 and Saturday is 6.
    for(int day=0;day<7;++day) {
        TEST_ASSERT_TRUE(onDay(0,day));
        TEST_ASSERT_EQUAL(day>=1 && day<=5,onDay(1,day));
        TEST_ASSERT_EQUAL(day==0 || day==6,onDay(2,day));
    }
    TEST_ASSERT_EQUAL(0,snoozeMs(0));
    TEST_ASSERT_EQUAL(300000,snoozeMs(1));
    TEST_ASSERT_EQUAL(600000,snoozeMs(2));
    // Left half snoozes, right half stops. With snooze off every touch stops.
    TEST_ASSERT_EQUAL(Snooze,answer(0,1));
    TEST_ASSERT_EQUAL(Snooze,answer(159,2));
    TEST_ASSERT_EQUAL(Stop,answer(160,1));
    TEST_ASSERT_EQUAL(Stop,answer(10,0));
    // A weekday alarm stays silent on Saturday and rings on Monday.
    Settings set;
    set.alarmOn=1;
    set.alarmHour=6;
    set.alarmMinute=30;
    set.alarmDays=1;
    Ring ring;
    tm t{};
    t.tm_year=127; t.tm_hour=6; t.tm_min=30;
    t.tm_yday=1; t.tm_wday=6;
    TEST_ASSERT_FALSE(due(ring,set,t));
    t.tm_yday=3; t.tm_wday=1;
    TEST_ASSERT_TRUE(due(ring,set,t));
    set.alarmDays=2;
    t.tm_yday=4; t.tm_wday=2;
    TEST_ASSERT_FALSE(due(ring,set,t));
    t.tm_yday=9; t.tm_wday=0;
    TEST_ASSERT_TRUE(due(ring,set,t));
    // Records saved by earlier releases keep loading.
    TEST_ASSERT_EQUAL(11,offsetof(Settings,alarmDays));
    TEST_ASSERT_EQUAL(13,offsetof(Settings,alarmTone));
    // The chime is the default: two notes, the second lower, then quiet.
    Settings fresh;
    TEST_ASSERT_EQUAL(AlarmTone,hit(160,120,ringPage));
    TEST_ASSERT_EQUAL_STRING("Chime",value(fresh,AlarmTone));
    advance(fresh,AlarmTone);
    TEST_ASSERT_EQUAL_STRING("Beeps",value(fresh,AlarmTone));
    advance(fresh,AlarmTone);
    TEST_ASSERT_EQUAL(0,fresh.alarmTone);
    int notes=0;
    for(uint32_t ms=0;ms<2000;++ms) notes+=chimeAt(ms)>0 && (ms==0 || chimeAt(ms-1)==0);
    TEST_ASSERT_EQUAL(2,notes);
    TEST_ASSERT_TRUE(chimeAt(100)>chimeAt(400) && chimeAt(400)>0);
    TEST_ASSERT_TRUE(chimeAt(100)<toneAt(10)); // Lower than the beeps.
    TEST_ASSERT_EQUAL(0,chimeAt(1000));
    TEST_ASSERT_EQUAL(0,chimeAt(chirpMs));
    TEST_ASSERT_EQUAL(chimeAt(100),chimeAt(60100));
    // It starts quietly, holds its level through a chime, and ends at full.
    TEST_ASSERT_EQUAL(10,chimeLevel(0));
    TEST_ASSERT_EQUAL(10,chimeLevel(1999));
    TEST_ASSERT_TRUE(chimeLevel(2000)>10);
    TEST_ASSERT_TRUE(chimeLevel(20000)<chimeLevel(40000));
    TEST_ASSERT_EQUAL(100,chimeLevel(46000));
    TEST_ASSERT_EQUAL(100,chimeLevel(ringMs));
}

void languages() {
    using namespace menu;
    Settings s;
    // English is the default and passes every text through.
    lang::now=lang::English;
    TEST_ASSERT_EQUAL_STRING("Hours",lang::tr("Hours"));
    TEST_ASSERT_EQUAL_STRING("Off",lang::tr("Screen","Off"));
    TEST_ASSERT_EQUAL_STRING("English",value(s,Language));
    advance(s,Language);
    TEST_ASSERT_EQUAL_STRING("Portugu\xc3\xaas",value(s,Language));
    advance(s,Language);
    TEST_ASSERT_EQUAL_STRING("Espa\xc3\xb1ol",value(s,Language));
    TEST_ASSERT_TRUE(valid(s));
    advance(s,Language);
    TEST_ASSERT_EQUAL(0,s.language);
    s.language=lang::count;
    TEST_ASSERT_FALSE(valid(s));
    s.language=0;
    TEST_ASSERT_EQUAL(14,offsetof(Settings,language));

    lang::now=lang::Portuguese;
    TEST_ASSERT_EQUAL_STRING("Formato",lang::tr("Hours"));
    TEST_ASSERT_EQUAL_STRING("07",lang::tr("07"));              // Not in the table.
    TEST_ASSERT_EQUAL_STRING("Apagada",lang::tr("Screen","Off")); // The same word, by row.
    TEST_ASSERT_EQUAL_STRING("Desligado",lang::tr("Alarm","Off"));
    TEST_ASSERT_EQUAL_STRING("Desligada",lang::tr("Snooze","Off"));
    TEST_ASSERT_EQUAL_STRING("Wi-Fi",lang::tr("Source","Wi-Fi"));
    lang::now=lang::Spanish;
    TEST_ASSERT_EQUAL_STRING("Fecha",lang::tr("Date"));
    TEST_ASSERT_EQUAL_STRING("No",lang::tr("Snooze","Off"));

    // Accented letters become a plain letter and a mark.
    const char *word="S\xc3\xa3o";
    TEST_ASSERT_EQUAL(3,lang::length(word));
    const char *at=word;
    TEST_ASSERT_EQUAL('S',lang::next(at).letter);
    const lang::Glyph a=lang::next(at);
    TEST_ASSERT_EQUAL('a',a.letter);
    TEST_ASSERT_EQUAL(lang::Tilde,a.mark);
    TEST_ASSERT_EQUAL('o',lang::next(at).letter);
    TEST_ASSERT_EQUAL(0,*at);
    TEST_ASSERT_TRUE(lang::drawable("Ol\xc3\xa1, a\xc3\xa7\xc3\xa3o"));
    TEST_ASSERT_FALSE(lang::drawable("\xc3\x81gua"));      // Capital A with an accent.
    TEST_ASSERT_FALSE(lang::drawable("\xe2\x82\xac"));     // Euro sign.
    TEST_ASSERT_FALSE(lang::drawable("\xc2\xbfQu\xc3\xa9?")); // Inverted question mark.
    TEST_ASSERT_EQUAL(0,lang::dots(lang::Plain).top|lang::dots(lang::Plain).below);
    TEST_ASSERT_TRUE(lang::dots(lang::Cedilla).below && !lang::dots(lang::Cedilla).top);
    TEST_ASSERT_TRUE(lang::dots(lang::Tilde).top && !lang::dots(lang::Tilde).under);

    // Every translation can be drawn, and no key appears twice.
    const size_t entries=sizeof(lang::table)/sizeof(lang::table[0]);
    for(size_t i=0;i<entries;++i) {
        const lang::Entry &entry=lang::table[i];
        TEST_ASSERT_TRUE_MESSAGE(lang::drawable(entry.pt),entry.pt);
        TEST_ASSERT_TRUE_MESSAGE(lang::drawable(entry.es),entry.es);
        TEST_ASSERT_TRUE_MESSAGE(entry.pt[0] && entry.es[0],entry.en);
        for(size_t j=0;j<i;++j) TEST_ASSERT_TRUE_MESSAGE(strcmp(entry.en,lang::table[j].en),entry.en);
    }
    for(const char *name : lang::names) TEST_ASSERT_TRUE(lang::drawable(name));

    // In every language the menu fits: titles in the page button, labels
    // beside the minus button, and label plus value across the row.
    for(uint8_t language=0;language<lang::count;++language) {
        lang::now=language;
        TEST_ASSERT_TRUE(lang::length(lang::tr("DONE"))<=9);
        for(int page=0;page<pages;++page) {
            const char *title=lang::tr(titles[page]);
            TEST_ASSERT_TRUE_MESSAGE(lang::length(title)<=9,title);
            if(language) TEST_ASSERT_NOT_NULL_MESSAGE(lang::find(titles[page]),titles[page]);
            for(int row=0;row<rows;++row) {
                const Target target=layout[page][row];
                if(target==None) continue;
                const char *name=lang::tr(label(target));
                if(language && label(target)[0] && strcmp(label(target),"Wi-Fi"))
                    TEST_ASSERT_NOT_NULL_MESSAGE(lang::find(label(target)),label(target));
                TEST_ASSERT_TRUE_MESSAGE(lang::length(name)<=11,name);
                // Walk every value a tap can reach.
                Settings walk;
                zoneChoice=0;
                for(int step=0;step<(wide(target) ? cityCount+1 : 3);++step) {
                    const char *shown=lang::tr(label(target),value(walk,target));
                    const int room=wide(target) ? 16 : stepper(target) ? 7 : 23-lang::length(name);
                    TEST_ASSERT_TRUE_MESSAGE(lang::length(shown)<=room,shown);
                    TEST_ASSERT_TRUE_MESSAGE(lang::drawable(shown),shown);
                    advance(walk,target,1);
                }
            }
        }
        TEST_ASSERT_TRUE(lang::length(lang::tr("Tap again"))<=23-5);
        // The clock face prompt at size 2 and the setup screen's small lines.
        TEST_ASSERT_TRUE(lang::length(lang::tr("TAP TO SET THE TIME"))<=19);
        for(const char *line : {"1. Scan with your phone","   camera, or join:","   Password:",
                                "2. Follow the page that","   opens, or browse to"})
            TEST_ASSERT_TRUE_MESSAGE(lang::length(lang::tr(line))<=25,line);
        for(const char *line : {"No Wi-Fi? Tap the screen to set the time by hand","Tap the screen to cancel",
                                "This can take 30 seconds","Keep the clock plugged in","Takes about two minutes"})
            TEST_ASSERT_TRUE_MESSAGE(lang::length(lang::tr(line))<=52,line);
        // Size 2 lines across the 320-pixel screen.
        for(const char *line : {"Phone connected","Waiting for phone","Joining your Wi-Fi","Could not join",
                                "Connected!","Save failed","Starting Wi-Fi setup","WI-FI SETUP","Checking...",
                                "Up to date","Could not update","Done. Restarting","Wi-Fi connected",
                                "Wi-Fi offline","Wi-Fi connecting","Waiting for time","Time from battery clock",
                                "Time synchronized","Time zone chosen","Time zone from Wi-Fi",
                                "Checking Wi-Fi zone","Time zone fallback"})
            TEST_ASSERT_TRUE_MESSAGE(lang::length(lang::tr(line))<=26,line);
        // Buttons.
        for(const char *line : {"INSTALL","LATER"}) TEST_ASSERT_TRUE(lang::length(lang::tr(line))<=10);
        for(const char *line : {"SNOOZE","STOP"}) TEST_ASSERT_TRUE(lang::length(lang::tr(line))<=7);
    }
    lang::now=lang::English;
    zoneChoice=0;
}

void touchCalibration() {
    using namespace touchmap;
    using Spot=touchmap::Point;
    // Readings a board with these edges gives at the four crosses.
    auto reading=[](Calibration c,Spot at) {
        const int across=c.left+(c.right-c.left)*at.x/319, down=c.top+(c.bottom-c.top)*at.y/239;
        return c.swapped ? Spot{down,across} : Spot{across,down};
    };
    for(Calibration board : {Calibration{199,3834,382,3714,true},Calibration{3700,300,3600,400,false},
                             Calibration{250,3800,3750,300,true}}) {
        Spot raw[targets];
        for(int i=0;i<targets;++i) raw[i]=reading(board,target[i]);
        Calibration found{};
        TEST_ASSERT_TRUE(solve(raw,found));
        TEST_ASSERT_EQUAL(board.swapped,found.swapped);
        TEST_ASSERT_INT_WITHIN(12,board.left,found.left);
        TEST_ASSERT_INT_WITHIN(12,board.right,found.right);
        TEST_ASSERT_INT_WITHIN(12,board.top,found.top);
        TEST_ASSERT_INT_WITHIN(12,board.bottom,found.bottom);
        // A press in the middle of each menu row lands in that row.
        for(int y=60;y<240;y+=40) {
            const Spot raw2=reading(board,{160,y});
            const Spot at=screen(raw2.x,raw2.y,found);
            TEST_ASSERT_INT_WITHIN(3,160,at.x);
            TEST_ASSERT_INT_WITHIN(3,y,at.y);
        }
    }
    // The same spot pressed four times, and a cross missed by a long way.
    Calibration found{};
    Spot same[targets]={{2000,2000},{2000,2000},{2000,2000},{2000,2000}};
    TEST_ASSERT_FALSE(solve(same,found));
    Spot raw[targets];
    for(int i=0;i<targets;++i) raw[i]=reading({199,3834,382,3714,true},target[i]);
    raw[2]=raw[0];
    TEST_ASSERT_FALSE(solve(raw,found));
    TEST_ASSERT_TRUE(usable({199,3834,382,3714,true}));
    TEST_ASSERT_TRUE(usable({3700,300,3600,400,false}));
    TEST_ASSERT_FALSE(usable({0,0,0,0,false}));
    TEST_ASSERT_FALSE(usable({200,3800,1000,1900,false}));
    // The menu row that starts it.
    menu::Settings s;
    TEST_ASSERT_EQUAL_STRING("Calibrate",menu::value(s,menu::TouchSetup));
    TEST_ASSERT_FALSE(menu::stepper(menu::TouchSetup));
}

void updateWatch() {
    using namespace updatemodel;
    Watch watch;
    // Nothing until the clock is online with the time, then a short wait.
    TEST_ASSERT_FALSE(watch.due(5000,false));
    TEST_ASSERT_FALSE(watch.due(60000,true));
    TEST_ASSERT_FALSE(watch.due(60000+firstMs-1,true));
    TEST_ASSERT_TRUE(watch.due(60000+firstMs,true));
    TEST_ASSERT_FALSE(watch.due(60000+firstMs,false)); // Offline again: wait.
    // After a look that worked, a day and up to an hour more.
    const uint32_t looked=60000+firstMs;
    watch.done(looked,true,123456789u);
    TEST_ASSERT_FALSE(watch.due(looked+dayMs-1,true));
    TEST_ASSERT_TRUE(watch.due(looked+dayMs+spreadMs,true));
    watch.done(looked,true,0);
    TEST_ASSERT_TRUE(watch.due(looked+dayMs,true));
    // After one that failed, an hour.
    watch.done(looked,false,987654321u);
    TEST_ASSERT_FALSE(watch.due(looked+retryMs-1,true));
    TEST_ASSERT_TRUE(watch.due(looked+retryMs,true));
    // The millisecond counter wraps after 49 days.
    watch.done(0xffffff00u,false,0);
    TEST_ASSERT_FALSE(watch.due(0xffffff10u,true));
    TEST_ASSERT_TRUE(watch.due(retryMs-0x100u,true));
    // The menu says so.
    menu::Settings s;
    menu::updateWaiting=false;
    TEST_ASSERT_EQUAL_STRING("Check",menu::value(s,menu::Update));
    menu::updateWaiting=true;
    TEST_ASSERT_EQUAL_STRING("Available",menu::value(s,menu::Update));
    menu::updateWaiting=false;
}

void timerAndStopwatch() {
    using namespace menu;
    using namespace timermodel;
    Settings s;
    TEST_ASSERT_EQUAL_STRING("TIMER",titles[timerPage]);
    TEST_ASSERT_EQUAL_STRING("LOOK",titles[lookPage]);
    TEST_ASSERT_EQUAL_STRING("ALARM",titles[alarmPage]);
    TEST_ASSERT_EQUAL(TimerMinutes,hit(160,40,timerPage));
    TEST_ASSERT_EQUAL(TimerRun,hit(160,80,timerPage));
    TEST_ASSERT_EQUAL(StopwatchRun,hit(160,120,timerPage));
    TEST_ASSERT_TRUE(stepper(TimerMinutes));
    TEST_ASSERT_FALSE(stepper(TimerRun));
    // Five minutes unless changed, from 1 to 99 and round again.
    TEST_ASSERT_EQUAL_STRING("5",value(s,TimerMinutes));
    advance(s,TimerMinutes,-1);
    TEST_ASSERT_EQUAL(4,s.timerMinutes);
    s.timerMinutes=1;
    advance(s,TimerMinutes,-1);
    TEST_ASSERT_EQUAL(99,s.timerMinutes);
    advance(s,TimerMinutes,1);
    TEST_ASSERT_EQUAL(1,s.timerMinutes);
    TEST_ASSERT_TRUE(valid(s));
    Settings bad=s;
    bad.timerMinutes=0;
    TEST_ASSERT_FALSE(valid(bad));
    bad.timerMinutes=100;
    TEST_ASSERT_FALSE(valid(bad));
    TEST_ASSERT_EQUAL(15,offsetof(Settings,timerMinutes));

    // The countdown shows the full time at the start and rings once.
    Countdown timer;
    TEST_ASSERT_EQUAL(0,timer.remaining(1000));
    TEST_ASSERT_FALSE(timer.finished(1000));
    timer.start(1000,5);
    TEST_ASSERT_EQUAL(300,timer.remaining(1000));
    TEST_ASSERT_EQUAL(300,timer.remaining(1001));
    TEST_ASSERT_EQUAL(299,timer.remaining(2000));
    TEST_ASSERT_EQUAL(1,timer.remaining(300999));
    TEST_ASSERT_FALSE(timer.finished(300999));
    TEST_ASSERT_TRUE(timer.finished(301000));
    TEST_ASSERT_FALSE(timer.finished(301001));
    TEST_ASSERT_FALSE(timer.running);
    timer.start(5000,1);
    timer.cancel();
    TEST_ASSERT_FALSE(timer.finished(999999));
    // Across the wrap of the millisecond counter.
    timer.start(0xffffff00u,1);
    TEST_ASSERT_EQUAL(60,timer.remaining(0xffffff00u));
    TEST_ASSERT_FALSE(timer.finished(59000u));
    TEST_ASSERT_TRUE(timer.finished(60000u-0x100u));

    // Start, stop, clear.
    Stopwatch watch;
    TEST_ASSERT_EQUAL(0,watch.elapsed(500));
    watch.tap(1000);
    TEST_ASSERT_EQUAL(Stopwatch::Running,watch.state);
    TEST_ASSERT_EQUAL(0,watch.elapsed(1999));
    TEST_ASSERT_EQUAL(83,watch.elapsed(84000));
    watch.tap(84500);
    TEST_ASSERT_EQUAL(Stopwatch::Stopped,watch.state);
    TEST_ASSERT_EQUAL(83,watch.elapsed(999999));
    watch.tap(999999);
    TEST_ASSERT_EQUAL(Stopwatch::Idle,watch.state);
    TEST_ASSERT_EQUAL(0,watch.elapsed(999999));

    // The header numerals can draw every character of a time.
    char text[12];
    format(0,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("00:00",text);
    format(299,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("04:59",text);
    format(3599,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("59:59",text);
    format(3600,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("1:00:00",text);
    format(4000000,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("99:59:59",text);
    TEST_ASSERT_TRUE(strlen(text)<sizeof(readout::Line{}.date));
    for(const char *c=text;*c;++c) TEST_ASSERT_TRUE((*c>='0' && *c<='9') || *c==':');

    // What the menu rows say.
    countdown=Countdown{};
    stopwatch=Stopwatch{};
    TEST_ASSERT_EQUAL_STRING("Start",value(s,TimerRun));
    TEST_ASSERT_EQUAL_STRING("Start",value(s,StopwatchRun));
    countdown.start(0,5);
    clockMs=61000;
    TEST_ASSERT_EQUAL_STRING("03:59",value(s,TimerRun));
    stopwatch.tap(1000);
    TEST_ASSERT_EQUAL_STRING("01:00",value(s,StopwatchRun));
    countdown=Countdown{};
    stopwatch=Stopwatch{};
}

void weatherOnTheFace() {
    using namespace weathermodel;
    // The start of a real reply, as the service lays it out.
    const char *reply="{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\",\"coordinates\":[-74.01,40.71,7]},"
        "\"properties\":{\"meta\":{\"updated_at\":\"2026-12-30T13:14:31Z\",\"units\":{\"air_temperature\":\"celsius\","
        "\"wind_speed\":\"m/s\"}},\"timeseries\":[{\"time\":\"2026-12-30T14:00:00Z\",\"data\":{\"instant\":{\"details\":"
        "{\"air_pressure_at_sea_level\":1019.4,\"air_temperature\":-3.6,\"cloud_area_fraction\":12.5,"
        "\"relative_humidity\":48.1,\"wind_from_direction\":300.2,\"wind_speed\":5.1}},\"next_12_hours\":{\"summary\":"
        "{\"symbol_code\":\"cloudy\"},\"details\":{}},\"next_1_hours\":{\"summary\":{\"symbol_code\":\"partlycloudy_night\"},"
        "\"details\":{\"precipitation_amount\":0.0}},\"next_6_hours\":{\"summary\":{\"symbol_code\":\"snow\"},"
        "\"details\":{\"precipitation_amount\":1.2}}}},{\"time\":\"2026-12-30T15:00:00Z\",\"data\":{\"instant\":{\"deta";
    weathermodel::Reading r;
    TEST_ASSERT_TRUE(parse(reply,r));
    TEST_ASSERT_EQUAL(-36,r.tenths); // Not the unit name in the header, and not a later step.
    TEST_ASSERT_EQUAL(Partly,r.sky); // The next hour, not the next twelve.
    TEST_ASSERT_TRUE(r.night);
    // Far ahead there is no hourly symbol.
    TEST_ASSERT_TRUE(parse("{\"timeseries\":[{\"data\":{\"instant\":{\"details\":{\"air_temperature\":21.25}},"
                           "\"next_6_hours\":{\"summary\":{\"symbol_code\":\"heavyrainshowersandthunder_day\"}}}}",r));
    TEST_ASSERT_EQUAL(213,r.tenths);
    TEST_ASSERT_EQUAL(Thunder,r.sky);
    TEST_ASSERT_FALSE(r.night);
    // Cut short, empty, or not a forecast.
    TEST_ASSERT_FALSE(parse("",r));
    TEST_ASSERT_FALSE(parse("{\"error\":\"Forbidden\"}",r));
    TEST_ASSERT_FALSE(parse("{\"timeseries\":[{\"data\":{\"instant\":{\"details\":{\"air_temperature\":",r));
    TEST_ASSERT_FALSE(parse("{\"timeseries\":[{\"data\":{\"instant\":{\"details\":{\"air_temperature\":5.0}},"
                            "\"next_1_hours\":{\"summary\":{\"symbol_code\":\"clearsk",r));
    TEST_ASSERT_FALSE(parse("{\"timeseries\":[{\"data\":{\"instant\":{\"details\":{\"air_temperature\":999}}}}",r));

    TEST_ASSERT_EQUAL(Clear,sky("clearsky_day"));
    TEST_ASSERT_EQUAL(Partly,sky("fair_night"));
    TEST_ASSERT_EQUAL(Partly,sky("partlycloudy_polartwilight"));
    TEST_ASSERT_EQUAL(Cloudy,sky("cloudy"));
    TEST_ASSERT_EQUAL(Fog,sky("fog"));
    TEST_ASSERT_EQUAL(Rain,sky("lightrainshowers_day"));
    TEST_ASSERT_EQUAL(Rain,sky("heavysleet"));
    TEST_ASSERT_EQUAL(Snow,sky("lightsnowshowers_night"));
    TEST_ASSERT_EQUAL(Thunder,sky("snowandthunder"));
    TEST_ASSERT_EQUAL(7,icon(Clear,true));
    TEST_ASSERT_EQUAL(7,icon(Partly,true));
    TEST_ASSERT_EQUAL(int(Rain),icon(Rain,true));
    TEST_ASSERT_EQUAL(int(Clear),icon(Clear,false));
    TEST_ASSERT_EQUAL(8,sizeof(icons)/sizeof(icons[0]));

    // Whole degrees, three characters at most.
    char text[6];
    whole(-36,false,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("-4",text);
    whole(-36,true,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("26",text);
    whole(0,true,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("32",text);
    whole(234,false,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("23",text);
    whole(235,false,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("24",text);
    whole(400,true,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("104",text);
    whole(-400,true,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("-40",text);
    for(int tenths=-600;tenths<=600;tenths+=7) for(bool f : {false,true}) {
        whole(tenths,f,text,sizeof(text));
        TEST_ASSERT_TRUE(strlen(text)<=3);
    }

    // The address carries two decimals and no more.
    char address[112];
    TEST_ASSERT_TRUE(url({4071,-7401,true},address,sizeof(address)));
    TEST_ASSERT_EQUAL_STRING("https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=40.71&lon=-74.01",address);
    TEST_ASSERT_TRUE(url({-5,7,true},address,sizeof(address)));
    TEST_ASSERT_NOT_NULL(strstr(address,"lat=-0.05&lon=0.07"));
    TEST_ASSERT_FALSE(url({0,0,false},address,sizeof(address)));
    TEST_ASSERT_TRUE(same({1,2,true},{1,2,true}));
    TEST_ASSERT_FALSE(same({1,2,true},{1,3,true}));
    TEST_ASSERT_TRUE(same({1,2,false},{9,9,false}));
    TEST_ASSERT_FALSE(same({1,2,true},{1,2,false}));

    // The chosen city gives the place. Automatic uses where the network put the clock.
    const Place network{-2355,-4663,true};
    TEST_ASSERT_TRUE(same(network,menu::placeOf(0,network)));
    int newYork=0, utc=0;
    for(int i=0;i<menu::cityCount;++i) {
        const menu::City &city=menu::cities[i];
        if(!strcmp(city.label,"New York")) newYork=i+1;
        if(!strcmp(city.label,"UTC")) utc=i+1;
        if(city.lat==menu::noPlace) continue;
        TEST_ASSERT_TRUE_MESSAGE(city.lat>=-9000 && city.lat<=9000 && city.lon>=-18000 && city.lon<=18000,city.label);
        // East of Greenwich is ahead of it: the longitude agrees with the zone.
        const int hours=zones::offset(*zones::find(city.zone),1800000000)/3600;
        TEST_ASSERT_TRUE_MESSAGE(abs(city.lon/1500-hours)<=3,city.label);
    }
    TEST_ASSERT_TRUE(same({4071,-7401,true},menu::placeOf(newYork,network)));
    TEST_ASSERT_FALSE(menu::placeOf(utc,network).known); // UTC is nowhere.

    // The gzip header, whole and a byte at a time, with every optional part.
    const uint8_t plain[]={0x1f,0x8b,8,0,0,0,0,0,0,3,0xaa,0xbb};
    GzipHeader header;
    const uint8_t *data=plain;
    size_t size=sizeof(plain);
    TEST_ASSERT_TRUE(header.skip(data,size));
    TEST_ASSERT_EQUAL(2,size);
    TEST_ASSERT_EQUAL_HEX8(0xaa,*data);
    const uint8_t full[]={0x1f,0x8b,8,4|8|16|2,0,0,0,0,0,3, 3,0,9,9,9, 'a','b',0, 'c',0, 1,2, 0xcc};
    header=GzipHeader{};
    size_t left=0;
    for(size_t i=0;i<sizeof(full);++i) {
        data=full+i;
        size=1;
        const bool done=header.skip(data,size);
        TEST_ASSERT_EQUAL(i>=sizeof(full)-2,done);
        left=size;
    }
    TEST_ASSERT_EQUAL(1,left); // The last byte is data, not header.
    const uint8_t wrong[]={0x1f,0x8c,8,0,0,0,0,0,0,3};
    header=GzipHeader{};
    data=wrong;
    size=sizeof(wrong);
    TEST_ASSERT_FALSE(header.skip(data,size));
    TEST_ASSERT_TRUE(header.bad);

    // Hours between requests, sooner after a failure, a day after a refusal.
    Schedule plan;
    TEST_ASSERT_FALSE(plan.due(1000,false,0));
    TEST_ASSERT_FALSE(plan.due(1000,true,0));
    TEST_ASSERT_FALSE(plan.due(1000+firstMs-1,true,0));
    TEST_ASSERT_TRUE(plan.due(1000+firstMs,true,0));
    plan.done(50000,Fetched,0);
    TEST_ASSERT_FALSE(plan.due(50000+everyMs-1,true,0));
    TEST_ASSERT_TRUE(plan.due(50000+everyMs,true,0));
    plan.done(50000,Fetched,spreadMs-1);
    TEST_ASSERT_FALSE(plan.due(50000+everyMs+spreadMs-2,true,0));
    TEST_ASSERT_TRUE(everyMs>=3u*3600000u);
    plan.done(50000,Failed,12345);
    TEST_ASSERT_TRUE(plan.due(50000+retryMs,true,0));
    plan.done(50000,Refused,12345);
    TEST_ASSERT_FALSE(plan.due(50000+refusedMs-1,true,0));
    plan.soon(70000);
    TEST_ASSERT_FALSE(plan.due(70000+soonMs-1,true,0));
    TEST_ASSERT_TRUE(plan.due(70000+soonMs,true,0));
    TEST_ASSERT_TRUE(onTheHour(0));
    TEST_ASSERT_FALSE(onTheHour(1));
    TEST_ASSERT_TRUE(fresh(staleMs-1,0));
    TEST_ASSERT_FALSE(fresh(staleMs,0));

    // The menu page, with the credit the licence asks for.
    menu::Settings s;
    TEST_ASSERT_EQUAL_STRING("WEATHER",menu::titles[menu::weatherPage]);
    TEST_ASSERT_EQUAL(menu::WeatherShow,menu::hit(160,40,menu::weatherPage));
    TEST_ASSERT_EQUAL(menu::WeatherCredit,menu::hit(160,120,menu::weatherPage));
    TEST_ASSERT_EQUAL_STRING("Celsius",menu::value(s,menu::WeatherShow));
    menu::advance(s,menu::WeatherShow);
    TEST_ASSERT_EQUAL_STRING("Fahrenheit",menu::value(s,menu::WeatherShow));
    menu::advance(s,menu::WeatherShow);
    TEST_ASSERT_EQUAL_STRING("Off",menu::value(s,menu::WeatherShow));
    TEST_ASSERT_TRUE(menu::valid(s));
    TEST_ASSERT_EQUAL_STRING("Data from MET Norway",menu::value(s,menu::WeatherCredit));
    TEST_ASSERT_TRUE(menu::banner(menu::WeatherCredit));
    TEST_ASSERT_EQUAL(16,offsetof(menu::Settings,weather));
}

void lookupRetries() {
    zones::Lookup job;
    TEST_ASSERT_FALSE(job.start(0));
    job.connect();
    TEST_ASSERT_TRUE(job.start(10));
    TEST_ASSERT_FALSE(job.start(20));
    job.connect();
    TEST_ASSERT_FALSE(job.finish(true)); // Reply belongs to previous connection
    TEST_ASSERT_TRUE(job.start(50));
    TEST_ASSERT_FALSE(job.finish(false));
    TEST_ASSERT_FALSE(job.start(600049));
    TEST_ASSERT_TRUE(job.start(600050));
    TEST_ASSERT_TRUE(job.finish(true));
    TEST_ASSERT_FALSE(job.start(1200050));
    job.connect();
    TEST_ASSERT_TRUE(job.start(1200051));
}

void usbSetup() {
    usbwifi::Session session;
    phone::Profiles saved{}, written{};
    saved.remember({"Old","test-password"});
    unsigned writes=0;
    auto send=[&](const char *line) {
        return session.command(line,saved,[&](const phone::Profiles &list){
            written=list;
            ++writes;
            return true;
        });
    };
    TEST_ASSERT_NULL(send("SCW1 SAVE"));
    TEST_ASSERT_EQUAL_STRING("SCW1 READY",send("SCW1 HELLO"));
    TEST_ASSERT_EQUAL_STRING("SCW1 OK",send("SCW1 BEGIN M2"));
    TEST_ASSERT_EQUAL_STRING("SCW1 OK",send("SCW1 ADD 436166c3a9:3132333435363738"));
    TEST_ASSERT_EQUAL_STRING("SCW1 OK",send("SCW1 ADD 46726565:"));
    TEST_ASSERT_EQUAL_STRING("SCW1 SAVED",send("SCW1 SAVE"));
    TEST_ASSERT_EQUAL(3,written.count);
    TEST_ASSERT_EQUAL_STRING("Café",written.entries[0].ssid);
    TEST_ASSERT_EQUAL_STRING("12345678",written.entries[0].password);
    TEST_ASSERT_EQUAL_STRING("Free",written.entries[1].ssid);
    TEST_ASSERT_EQUAL_STRING("Old",written.entries[2].ssid);
    send("SCW1 HELLO"); send("SCW1 BEGIN R1"); send("SCW1 ADD 41:");
    TEST_ASSERT_EQUAL_STRING("SCW1 SAVED",send("SCW1 SAVE"));
    TEST_ASSERT_EQUAL(1,written.count);
    send("SCW1 HELLO"); send("SCW1 BEGIN M2"); send("SCW1 ADD 41:");
    TEST_ASSERT_EQUAL_STRING("SCW1 INVALID",send("SCW1 ADD 41:"));
    TEST_ASSERT_NULL(send("SCW1 SAVE"));
    for(auto bad:{"SCW1 ADD 00:","SCW1 ADD 41:31","SCW1 ADD :","SCW1 ADD 0:","SCW1 ADD xx:"}) {
        send("SCW1 HELLO"); send("SCW1 BEGIN M1");
        TEST_ASSERT_EQUAL_STRING("SCW1 INVALID",send(bad));
    }
    send("SCW1 HELLO"); send("SCW1 BEGIN R2"); send("SCW1 ADD 41:");
    TEST_ASSERT_EQUAL_STRING("SCW1 INVALID",send("SCW1 SAVE"));
    for(char c='1';c<='7';++c) {
        phone::Entry e={"test0","sample-key"};
        e.ssid[4]=c;
        saved.remember(e);
    }
    send("SCW1 HELLO"); send("SCW1 BEGIN M1"); send("SCW1 ADD 41:");
    TEST_ASSERT_EQUAL_STRING("SCW1 FULL",send("SCW1 SAVE"));
    TEST_ASSERT_EQUAL(2,writes);
    send("SCW1 HELLO"); send("SCW1 BEGIN M1"); send("SCW1 ADD 4f6c64:");
    TEST_ASSERT_EQUAL_STRING("SCW1 SAVED",send("SCW1 SAVE"));
    TEST_ASSERT_EQUAL(8,written.count);
    TEST_ASSERT_EQUAL_STRING("",written.entries[0].password);
}

// Values recorded from a dual-USB CYD: 149 mV lit, 170 to 240 mV covered.
void nightBacklight() {
    const brightness::Limits limits{172,160,1500};
    brightness::Sensor sensor;
    TEST_ASSERT_FALSE(brightness::update(sensor,149,0,limits));
    // A passing shadow shorter than the dwell changes nothing.
    TEST_ASSERT_FALSE(brightness::update(sensor,230,100,limits));
    TEST_ASSERT_FALSE(brightness::update(sensor,230,1500,limits));
    TEST_ASSERT_FALSE(brightness::update(sensor,149,1550,limits));
    TEST_ASSERT_FALSE(brightness::update(sensor,230,1600,limits));
    TEST_ASSERT_FALSE(brightness::update(sensor,230,3000,limits));
    TEST_ASSERT_TRUE(brightness::update(sensor,230,3100,limits));
    // Readings between the limits hold the state, however long they last.
    TEST_ASSERT_TRUE(brightness::update(sensor,165,3200,limits));
    TEST_ASSERT_TRUE(brightness::update(sensor,165,90000,limits));
    TEST_ASSERT_TRUE(brightness::update(sensor,150,90100,limits));
    TEST_ASSERT_FALSE(brightness::update(sensor,150,91600,limits));
    // The dwell survives the millisecond counter wrapping.
    brightness::Sensor late;
    brightness::update(late,230,0xfffffc00u,limits);
    TEST_ASSERT_FALSE(brightness::update(late,230,0xffffff00u,limits));
    TEST_ASSERT_TRUE(brightness::update(late,230,0x00000400u,limits));
    // The fade always arrives and never overshoots.
    for(int goal : {327,brightness::full}) {
        int duty=goal==327 ? brightness::full : 327, steps=0;
        while(duty!=goal && steps<400) {
            int next=brightness::step(duty,goal);
            TEST_ASSERT_TRUE(goal<duty ? next<duty && next>=goal : next>duty && next<=goal);
            duty=next;
            ++steps;
        }
        TEST_ASSERT_EQUAL(goal,duty);
        TEST_ASSERT_LESS_THAN(120,steps);
    }
}

void touchMenu() {
    using namespace menu;
    TEST_ASSERT_EQUAL(None,hit(160,20,0));
    TEST_ASSERT_EQUAL(Language,hit(0,40,0));
    TEST_ASSERT_EQUAL(Language,hit(319,79,0));
    TEST_ASSERT_EQUAL(Hours,hit(160,80,0));
    TEST_ASSERT_EQUAL(Date,hit(160,159,0));
    TEST_ASSERT_EQUAL(Light,hit(160,160,0));
    TEST_ASSERT_EQUAL(Light,hit(160,199,0));
    TEST_ASSERT_EQUAL(More,hit(159,200,0));
    TEST_ASSERT_EQUAL(Done,hit(160,200,0));
    TEST_ASSERT_EQUAL(More,hit(5,239,lookPage));
    TEST_ASSERT_EQUAL(None,hit(320,100,0));
    TEST_ASSERT_EQUAL(Theme,hit(160,40,lookPage));
    TEST_ASSERT_EQUAL(Crew,hit(160,119,lookPage));
    TEST_ASSERT_EQUAL(None,hit(160,120,lookPage));
    TEST_ASSERT_EQUAL(None,hit(160,199,lookPage));
    TEST_ASSERT_EQUAL(AlarmOn,hit(160,40,alarmPage));
    TEST_ASSERT_EQUAL(AlarmTest,hit(160,199,alarmPage));
    TEST_ASSERT_EQUAL(Version,hit(160,40,pages-1));
    TEST_ASSERT_EQUAL(Update,hit(160,119,pages-1));
    TEST_ASSERT_EQUAL(Wifi,hit(160,120,pages-1));
    TEST_ASSERT_EQUAL(TouchSetup,hit(160,160,pages-1));
    TEST_ASSERT_EQUAL(None,hit(160,100,pages));
    TEST_ASSERT_EQUAL(2,rowOf(Date));
    TEST_ASSERT_EQUAL(1,rowOf(Crew));
    TEST_ASSERT_EQUAL(-1,rowOf(Done));
    TEST_ASSERT_EQUAL(-1,rowOf(None));
    Settings s;
    TEST_ASSERT_EQUAL_STRING("24-hour",value(s,Hours));
    TEST_ASSERT_EQUAL_STRING("Site",value(s,Theme));
    TEST_ASSERT_EQUAL_STRING("Builders",value(s,Crew));
    for(Target row : {Hours,Date,Light,Theme,Crew}) {
        int cycle=row==Hours ? 2 : row==Theme ? int(themes::paletteCount) :
                  row==Crew ? int(themes::outfitCount) : 3;
        Settings start=s;
        for(int i=0;i<cycle;++i) {
            advance(s,row);
            TEST_ASSERT_TRUE(valid(s));
            TEST_ASSERT_EQUAL(i==cycle-1,same(s,start));
            // Every value fits its column: 14 characters at 12 pixels.
            TEST_ASSERT_TRUE(strlen(value(s,row))<=14);
        }
    }
    for(Target action : {Done,Wifi,More,None,AlarmTest,Version,Update}) advance(s,action);
    TEST_ASSERT_TRUE(same(s,Settings{}));
    // The first release stored three bytes. The record may only grow.
    TEST_ASSERT_EQUAL(17,sizeof(Settings));
    TEST_ASSERT_EQUAL(5,offsetof(Settings,alarmOn));
    TEST_ASSERT_EQUAL(3,offsetof(Settings,theme));
    // Bars and small text must stand out from every background.
    for(const auto &look : themes::palettes) {
        auto luma=[](uint16_t c) { return 2*(c>>11)*8+5*((c>>5)&63)*4+(c&31)*8; };
        TEST_ASSERT_TRUE(abs(luma(look.fill)-luma(look.paper))>900);
        TEST_ASSERT_TRUE(abs(luma(look.text)-luma(look.paper))>900);
    }
    TEST_ASSERT_EQUAL_HEX16(0xffff,themes::rgb(255,255,255));
    TEST_ASSERT_EQUAL_HEX16(0xf800,themes::rgb(255,0,0));
    TEST_ASSERT_EQUAL_HEX16(0x07e0,themes::rgb(0,255,0));
    Settings bad;
    bad.date=3;
    TEST_ASSERT_FALSE(valid(bad));
    bad=Settings{};
    bad.theme=themes::paletteCount;
    TEST_ASSERT_FALSE(valid(bad));
    bad=Settings{};
    bad.crew=themes::outfitCount;
    TEST_ASSERT_FALSE(valid(bad));

    // Either axis may run backwards, and the channels may be exchanged.
    touchmap::Calibration plain{200,3700,240,3800,false};
    TEST_ASSERT_EQUAL(0,touchmap::screen(200,240,plain).x);
    TEST_ASSERT_EQUAL(319,touchmap::screen(3700,3800,plain).x);
    TEST_ASSERT_EQUAL(239,touchmap::screen(3700,3800,plain).y);
    TEST_ASSERT_EQUAL(0,touchmap::screen(50,4095,plain).x);
    TEST_ASSERT_EQUAL(239,touchmap::screen(50,4095,plain).y);
    touchmap::Calibration turned{3700,200,240,3800,true};
    TEST_ASSERT_EQUAL(0,touchmap::screen(240,3700,turned).x);
    TEST_ASSERT_EQUAL(0,touchmap::screen(240,3700,turned).y);
    TEST_ASSERT_EQUAL(319,touchmap::screen(3800,200,turned).x);
    TEST_ASSERT_EQUAL(239,touchmap::screen(3800,200,turned).y);
}

void twelveHour() {
    TEST_ASSERT_EQUAL(masks[1],format12(0,5).digits[0]);
    TEST_ASSERT_EQUAL(masks[2],format12(0,5).digits[1]);
    TEST_ASSERT_EQUAL(masks[1],format12(12,0).digits[0]);
    TEST_ASSERT_EQUAL(0,format12(13,0).digits[0]);
    TEST_ASSERT_EQUAL(masks[1],format12(13,0).digits[1]);
    TEST_ASSERT_EQUAL(0,format12(9,59).digits[0]);
    TEST_ASSERT_EQUAL(masks[1],format12(22,0).digits[0]);
    // The crew copes with an empty tens place through a whole day.
    for(int m=0;m<1440;++m) {
        int n=(m+1)%1440;
        checkShift(format12(m/60,m%60),format12(n/60,n%60),m);
    }
    readout::Line line;
    tm t{};
    t.tm_year=124;
    t.tm_mon=1;
    t.tm_mday=29;
    t.tm_hour=15;
    t.tm_min=5;
    t.tm_sec=7;
    line.set(t,1,true);
    TEST_ASSERT_EQUAL_STRING("03:05:07",line.clock);
    TEST_ASSERT_EQUAL_STRING("02/29/2024",line.date);
    t.tm_hour=0;
    line.set(t,2,true);
    TEST_ASSERT_EQUAL_STRING("12:05:07",line.clock);
    TEST_ASSERT_EQUAL_STRING("2024-02-29",line.date);
    line.set(t,0,false);
    TEST_ASSERT_EQUAL_STRING("00:05:07",line.clock);
}

void wifiPortal() {
    using namespace portalmodel;
    TEST_ASSERT_TRUE(passwordOk("",0));
    TEST_ASSERT_FALSE(passwordOk("1234567",7));
    TEST_ASSERT_TRUE(passwordOk("12345678",8));
    char longest[65];
    memset(longest,'z',64);
    longest[64]=0;
    TEST_ASSERT_TRUE(passwordOk(longest,63));
    TEST_ASSERT_FALSE(passwordOk(longest,64));
    memset(longest,'A',64);
    TEST_ASSERT_TRUE(passwordOk(longest,64));
    TEST_ASSERT_FALSE(passwordOk("1234\n5678",9));
    TEST_ASSERT_FALSE(passwordOk("1234\0005678",9));

    // A hostile network name reaches the page as inert hex and survives the
    // round trip through the same decoder USB setup uses.
    const char name[]="<img src=x onerror=alert(1)>\"'";
    char encoded[65], decoded[33];
    hex(name,strlen(name),encoded);
    for(const char *c=encoded;*c;++c) TEST_ASSERT_TRUE((*c>='0' && *c<='9') || (*c>='a' && *c<='f'));
    TEST_ASSERT_TRUE(usbwifi::decode(encoded,strlen(encoded),decoded));
    TEST_ASSERT_EQUAL_STRING(name,decoded);
    char full[33], wide[65];
    memset(full,0xe9,32);
    full[32]=0;
    hex(full,32,wide);
    TEST_ASSERT_TRUE(usbwifi::decode(wide,64,decoded));
    TEST_ASSERT_EQUAL_MEMORY(full,decoded,33);

    TEST_ASSERT_EQUAL_STRING("The clock cannot see that network.",why(201));
    TEST_ASSERT_EQUAL_STRING("The password looks wrong.",why(15));
    TEST_ASSERT_EQUAL_STRING("The network did not answer.",why(0));
    for(unsigned code : {0u,2u,8u,15u,201u,202u,204u}) {
        TEST_ASSERT_TRUE(strlen(brief(code))<=26);
        TEST_ASSERT_NULL(strchr(why(code),'"'));
    }

    char qr[64];
    TEST_ASSERT_TRUE(wifiQr("TSRS-1A2B","abcd2345",qr,sizeof(qr)));
    TEST_ASSERT_EQUAL_STRING("WIFI:T:WPA;S:TSRS-1A2B;P:abcd2345;;",qr);
    TEST_ASSERT_TRUE(wifiQr("a;b","c:d\\",qr,sizeof(qr)));
    TEST_ASSERT_EQUAL_STRING("WIFI:T:WPA;S:a\\;b;P:c\\:d\\\\;;",qr);
    TEST_ASSERT_FALSE(wifiQr("TSRS-1A2B","abcd2345",qr,20));
    TEST_ASSERT_EQUAL_STRING("",qr);
}

void manualTime() {
    using namespace timemodel;
    Wall w;
    w.year=2027; w.month=1; w.day=1; w.hour=0; w.minute=0; w.second=0;
    TEST_ASSERT_TRUE(flat(w)==1798761600);
    w.year=2028; w.month=2; w.day=29; w.hour=23; w.minute=59; w.second=58;
    Wall back=fromFlat(flat(w));
    TEST_ASSERT_EQUAL(2028,back.year);
    TEST_ASSERT_EQUAL(2,back.month);
    TEST_ASSERT_EQUAL(29,back.day);
    TEST_ASSERT_EQUAL(23,back.hour);
    TEST_ASSERT_EQUAL(59,back.minute);
    TEST_ASSERT_EQUAL(58,back.second);
    TEST_ASSERT_TRUE(flat(fromFlat(0))==0);
    TEST_ASSERT_TRUE(valid(w));
    TEST_ASSERT_FALSE(valid(fromFlat(0)));
    // Every day in range survives the round trip.
    for(int64_t day=flat(Wall{})/86400;day<flat(Wall{})/86400+13*366;++day) {
        Wall there=fromFlat(day*86400+3661);
        TEST_ASSERT_TRUE(flat(there)==day*86400+3661);
        TEST_ASSERT_TRUE(there.day>=1 && there.day<=daysIn(there.year,there.month));
    }

    // Fields turn on their own.
    step(w,Hour,1);
    TEST_ASSERT_EQUAL(0,w.hour);
    TEST_ASSERT_EQUAL(29,w.day);
    TEST_ASSERT_EQUAL(58,w.second);
    step(w,Hour,-1);
    TEST_ASSERT_EQUAL(23,w.hour);
    step(w,Minute,1);
    TEST_ASSERT_EQUAL(0,w.minute);
    TEST_ASSERT_EQUAL(23,w.hour);
    TEST_ASSERT_EQUAL(0,w.second);
    step(w,Minute,-1);
    TEST_ASSERT_EQUAL(59,w.minute);
    step(w,Day,1);
    TEST_ASSERT_EQUAL(1,w.day);
    TEST_ASSERT_EQUAL(2,w.month);
    step(w,Day,-1);
    TEST_ASSERT_EQUAL(29,w.day);
    step(w,Year,1); // No 29 February in 2029.
    TEST_ASSERT_EQUAL(2029,w.year);
    TEST_ASSERT_EQUAL(28,w.day);
    w.month=1; w.day=31;
    step(w,Month,1);
    TEST_ASSERT_EQUAL(2,w.month);
    TEST_ASSERT_EQUAL(28,w.day);
    step(w,Month,-2);
    TEST_ASSERT_EQUAL(12,w.month);
    TEST_ASSERT_EQUAL(2029,w.year);
    step(w,Month,1);
    TEST_ASSERT_EQUAL(1,w.month);
    for(int i=0;i<40;++i) step(w,Year,1);
    TEST_ASSERT_EQUAL(lastYear,w.year);
    for(int i=0;i<40;++i) step(w,Year,-1);
    TEST_ASSERT_EQUAL(firstYear,w.year);
    TEST_ASSERT_TRUE(valid(w));

    // The clock is set so that its own face shows what was asked for.
    w=Wall{};
    w.year=2027; w.month=6; w.day=15; w.hour=9; w.minute=30; w.second=0;
    auto plain=[](int64_t t) { return fromFlat(t); };
    auto ahead=[](int64_t t) { return fromFlat(t+36000); };
    auto behind=[](int64_t t) { return fromFlat(t-3*3600-1800); };
    TEST_ASSERT_TRUE(utc(w,plain)==flat(w));
    TEST_ASSERT_TRUE(utc(w,ahead)==flat(w)-36000);
    TEST_ASSERT_TRUE(utc(w,behind)==flat(w)+3*3600+1800);
    // An hour is added from a given moment on, as daylight saving does.
    static int64_t change;
    change=flat(w);
    auto shifting=[](int64_t t) { return fromFlat(t+(t>=change ? 7200 : 3600)); };
    for(int hours : {-30,-3,3,30}) {
        Wall asked=fromFlat(flat(w)+hours*3600);
        TEST_ASSERT_TRUE(flat(shifting(utc(asked,shifting)))==flat(asked));
    }

    // The menu pages built on it.
    using namespace menu;
    TEST_ASSERT_EQUAL_STRING("TIME",titles[timePage]);
    TEST_ASSERT_EQUAL_STRING("DATE",titles[timePage+1]);
    TEST_ASSERT_EQUAL(SetHour,hit(160,40,timePage));
    TEST_ASSERT_EQUAL(SetMinute,hit(160,80,timePage));
    TEST_ASSERT_EQUAL(TimeSource,hit(160,120,timePage));
    TEST_ASSERT_EQUAL(SetDay,hit(160,40,timePage+1));
    TEST_ASSERT_EQUAL(SetMonth,hit(160,80,timePage+1));
    TEST_ASSERT_EQUAL(SetYear,hit(160,120,timePage+1));
    TEST_ASSERT_EQUAL(Version,hit(160,40,pages-1));
    TEST_ASSERT_EQUAL(Hour,fieldOf(SetHour));
    TEST_ASSERT_EQUAL(Year,fieldOf(SetYear));
    TEST_ASSERT_FALSE(timeField(TimeSource));
    TEST_ASSERT_FALSE(timeField(AlarmHour));
    Settings s;
    wall=Wall{};
    wall.year=2027; wall.month=12; wall.day=5; wall.hour=15; wall.minute=7;
    timeLocked=false;
    TEST_ASSERT_TRUE(stepper(SetMinute) && stepper(SetYear));
    TEST_ASSERT_FALSE(stepper(TimeSource));
    TEST_ASSERT_EQUAL_STRING("15",value(s,SetHour));
    TEST_ASSERT_EQUAL_STRING("07",value(s,SetMinute));
    TEST_ASSERT_EQUAL_STRING("5",value(s,SetDay));
    TEST_ASSERT_EQUAL_STRING("Dec",value(s,SetMonth));
    TEST_ASSERT_EQUAL_STRING("2027",value(s,SetYear));
    s.twelveHour=1;
    TEST_ASSERT_EQUAL_STRING("3 PM",value(s,SetHour));
    wall.hour=0;
    TEST_ASSERT_EQUAL_STRING("12 AM",value(s,SetHour));
    timeSource=NotSet;
    TEST_ASSERT_EQUAL_STRING("Not set",value(s,TimeSource));
    timeSource=ByHand;
    TEST_ASSERT_EQUAL_STRING("Hand",value(s,TimeSource));
    timeSource=FromWifi;
    TEST_ASSERT_EQUAL_STRING("Wi-Fi",value(s,TimeSource));
    // The network owns the clock while it is connected.
    timeLocked=true;
    TEST_ASSERT_FALSE(stepper(SetHour) || stepper(SetDay));
    TEST_ASSERT_TRUE(stepper(AlarmHour));
    timeLocked=false;
    // Stepping the clock never changes a stored setting.
    Settings before=s;
    for(Target t : {SetHour,SetMinute,SetDay,SetMonth,SetYear,TimeSource}) advance(s,t,1);
    TEST_ASSERT_TRUE(same(before,s));
}

void batteryClock() {
    using namespace rtcmodel;
    timemodel::Wall w, back;
    w.year=2027; w.month=12; w.day=31; w.hour=23; w.minute=59; w.second=58;
    uint8_t raw[7];
    encode(w,raw);
    const uint8_t expected[7]={0x58,0x59,0x23,6,0x31,0x12,0x27}; // A Friday.
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected,raw,7);
    TEST_ASSERT_TRUE(decode(raw,back));
    TEST_ASSERT_TRUE(timemodel::flat(back)==timemodel::flat(w));
    // Every hour and a spread of dates survive the round trip.
    for(int64_t t=timemodel::flat(timemodel::Wall{});t<timemodel::flat(w);t+=86400*17+3600+61) {
        encode(timemodel::fromFlat(t),raw);
        TEST_ASSERT_TRUE(decode(raw,back));
        TEST_ASSERT_TRUE(timemodel::flat(back)==t);
    }
    // 12-hour form written by other software.
    uint8_t noon[7]={0x00,0x30,0x72,1,0x05,0x06,0x27}, midnight[7]={0x00,0x30,0x52,1,0x05,0x06,0x27};
    TEST_ASSERT_TRUE(decode(noon,back));
    TEST_ASSERT_EQUAL(12,back.hour);
    TEST_ASSERT_TRUE(decode(midnight,back));
    TEST_ASSERT_EQUAL(0,back.hour);
    uint8_t evening[7]={0x00,0x30,0x69,1,0x05,0x06,0x27};
    TEST_ASSERT_TRUE(decode(evening,back));
    TEST_ASSERT_EQUAL(21,back.hour);
    // A chip that was never set, and nonsense, are refused.
    uint8_t fresh[7]={0,0,0,1,1,1,0}, junk[7]={0xff,0xff,0xff,0xff,0xff,0xff,0xff};
    uint8_t wrongDay[7]={0x00,0x00,0x12,1,0x30,0x02,0x27}, notBcd[7]={0x0a,0x00,0x12,1,0x05,0x06,0x27};
    TEST_ASSERT_FALSE(decode(fresh,back));
    TEST_ASSERT_FALSE(decode(junk,back));
    TEST_ASSERT_FALSE(decode(wrongDay,back));
    TEST_ASSERT_FALSE(decode(notBcd,back));

    char zone[24];
    zoneText(36000,zone,sizeof(zone));
    TEST_ASSERT_EQUAL_STRING("LCL-10:00:00",zone);
    zoneText(-3*3600,zone,sizeof(zone));
    TEST_ASSERT_EQUAL_STRING("LCL+3:00:00",zone);
    zoneText(5*3600+1800,zone,sizeof(zone));
    TEST_ASSERT_EQUAL_STRING("LCL-5:30:00",zone);
    TEST_ASSERT_TRUE(offsetOk(-12*3600) && offsetOk(14*3600));
    TEST_ASSERT_FALSE(offsetOk(15*3600));
    // The fixed zone really gives that local time.
    setenv("TZ","LCL+3:00:00",1);
    tzset();
    time_t moment=1798761600; // 2027-01-01 00:00 UTC
    tm local{};
    localtime_r(&moment,&local);
    TEST_ASSERT_EQUAL(21,local.tm_hour);
    TEST_ASSERT_EQUAL(31,local.tm_mday);
    unsetenv("TZ");
    tzset();

    using namespace menu;
    Settings s;
    TEST_ASSERT_EQUAL(ClockChip,hit(160,160,timePage));
    clockChip=0;
    TEST_ASSERT_EQUAL_STRING("None",value(s,ClockChip));
    clockChip=2;
    TEST_ASSERT_EQUAL_STRING("Running",value(s,ClockChip));
    timeSource=FromBattery;
    TEST_ASSERT_EQUAL_STRING("Battery",value(s,TimeSource));
    TEST_ASSERT_FALSE(stepper(ClockChip));
}

void dailyAlarm() {
    using namespace menu;
    Settings s;
    TEST_ASSERT_EQUAL_STRING("Off",value(s,AlarmOn));
    TEST_ASSERT_EQUAL_STRING("07",value(s,AlarmHour));
    TEST_ASSERT_EQUAL_STRING("00",value(s,AlarmMinute));
    // Steppers wrap both ways. Minutes snap to fives.
    TEST_ASSERT_EQUAL(0,direction(100));
    TEST_ASSERT_EQUAL(-1,direction(minusX));
    TEST_ASSERT_EQUAL(1,direction(plusX));
    advance(s,AlarmMinute,-1);
    TEST_ASSERT_EQUAL(55,s.alarmMinute);
    advance(s,AlarmMinute,1);
    TEST_ASSERT_EQUAL(0,s.alarmMinute);
    s.alarmMinute=33;
    advance(s,AlarmMinute,1);
    TEST_ASSERT_EQUAL(35,s.alarmMinute);
    s.alarmMinute=33;
    advance(s,AlarmMinute,-1);
    TEST_ASSERT_EQUAL(25,s.alarmMinute);
    s.alarmHour=0;
    advance(s,AlarmHour,-1);
    TEST_ASSERT_EQUAL(23,s.alarmHour);
    advance(s,AlarmHour,1);
    TEST_ASSERT_EQUAL(0,s.alarmHour);
    for(int i=0;i<48;++i) {
        advance(s,AlarmHour,i%3 ? 1 : -1);
        advance(s,AlarmMinute,i%2 ? 1 : -1);
        TEST_ASSERT_TRUE(valid(s));
    }
    s.twelveHour=1;
    const char *expected[]={"12 AM","1 AM","11 AM","12 PM","1 PM","11 PM"};
    const int hours[]={0,1,11,12,13,23};
    for(int i=0;i<6;++i) {
        s.alarmHour=uint8_t(hours[i]);
        TEST_ASSERT_EQUAL_STRING(expected[i],value(s,AlarmHour));
    }
    Settings bad;
    bad.alarmHour=24;
    TEST_ASSERT_FALSE(valid(bad));
    bad=Settings{};
    bad.alarmMinute=60;
    TEST_ASSERT_FALSE(valid(bad));

    // Rings once in its minute, every day, and only when switched on.
    alarmmodel::Ring ring;
    Settings set;
    set.alarmHour=6;
    set.alarmMinute=30;
    tm t{};
    t.tm_year=126;
    t.tm_yday=10;
    t.tm_hour=6;
    t.tm_min=30;
    TEST_ASSERT_FALSE(alarmmodel::due(ring,set,t));
    set.alarmOn=1;
    t.tm_min=29;
    TEST_ASSERT_FALSE(alarmmodel::due(ring,set,t));
    t.tm_min=30;
    TEST_ASSERT_TRUE(alarmmodel::due(ring,set,t));
    t.tm_sec=40;
    TEST_ASSERT_FALSE(alarmmodel::due(ring,set,t));
    t.tm_min=31;
    TEST_ASSERT_FALSE(alarmmodel::due(ring,set,t));
    t.tm_yday=11;
    t.tm_min=30;
    t.tm_sec=0;
    TEST_ASSERT_TRUE(alarmmodel::due(ring,set,t));
    t.tm_year=127;
    TEST_ASSERT_TRUE(alarmmodel::due(ring,set,t));

    // Four beeps, then quiet, every second. The sound test ends in silence.
    int beeps=0;
    for(uint32_t ms=0;ms<1000;++ms)
        beeps+=alarmmodel::toneAt(ms)>0 && (ms==0 || alarmmodel::toneAt(ms-1)==0);
    TEST_ASSERT_EQUAL(4,beeps);
    TEST_ASSERT_EQUAL(0,alarmmodel::toneAt(700));
    TEST_ASSERT_EQUAL(alarmmodel::toneAt(10),alarmmodel::toneAt(60010));
    TEST_ASSERT_EQUAL(0,alarmmodel::toneAt(alarmmodel::chirpMs));
}

void wifiUpdates() {
    using namespace updatemodel;
    TEST_ASSERT_TRUE(newer("0.7.1","v0.7.0-beta"));
    TEST_ASSERT_TRUE(newer("0.7.10","v0.7.9-beta")); // Numbers, not text.
    TEST_ASSERT_FALSE(newer("0.7.9","v0.7.10-beta"));
    TEST_ASSERT_TRUE(newer("v0.10.0","v0.9.9"));
    TEST_ASSERT_TRUE(newer("1.0","0.99.99"));
    TEST_ASSERT_TRUE(newer("0.6.2-beta","v0.6.1-test"));
    // Never sideways, never backwards, never on text it cannot read.
    TEST_ASSERT_FALSE(newer("0.7.0","v0.7.0-beta"));
    TEST_ASSERT_FALSE(newer("0.6.9","v0.7.0"));
    TEST_ASSERT_FALSE(newer("latest","v0.7.0"));
    TEST_ASSERT_FALSE(newer("","v0.7.0"));
    TEST_ASSERT_FALSE(newer(nullptr,"v0.7.0"));
    TEST_ASSERT_FALSE(newer("9.9.9","unknown"));
    TEST_ASSERT_FALSE(newer("99999999999.0.0","v0.7.0"));
    TEST_ASSERT_FALSE(newer("-1.0.0","v0.7.0"));
    TEST_ASSERT_EQUAL(3,parse("v1.2.3.4").part[2]);

    uint8_t sum[32];
    TEST_ASSERT_TRUE(digest("8f987411c52dc1394bc6b3c2e75f2a80ef3471c1a29ed3f544bfa2d9c1c0e951",sum));
    TEST_ASSERT_EQUAL_HEX8(0x8f,sum[0]);
    TEST_ASSERT_EQUAL_HEX8(0x51,sum[31]);
    TEST_ASSERT_TRUE(digest("8F987411C52DC1394BC6B3C2E75F2A80EF3471C1A29ED3F544BFA2D9C1C0E951",sum));
    TEST_ASSERT_EQUAL_HEX8(0x98,sum[1]);
    TEST_ASSERT_FALSE(digest("8f98",sum));
    TEST_ASSERT_FALSE(digest("zf987411c52dc1394bc6b3c2e75f2a80ef3471c1a29ed3f544bfa2d9c1c0e951",sum));
    TEST_ASSERT_FALSE(digest(nullptr,sum));

    // The signed text matches tools/sign-update.py, whatever the hex case was.
    char text[128];
    TEST_ASSERT_TRUE(digest("8F987411C52DC1394BC6B3C2E75F2A80EF3471C1A29ED3F544BFA2D9C1C0E951",sum));
    size_t size=message("0.7.1",sum,text,sizeof(text));
    TEST_ASSERT_EQUAL_STRING("crew-update-v1\n0.7.1\n"
        "8f987411c52dc1394bc6b3c2e75f2a80ef3471c1a29ed3f544bfa2d9c1c0e951\n",text);
    TEST_ASSERT_EQUAL(strlen(text),size);
    TEST_ASSERT_EQUAL(0,message("0.7.1\nextra",sum,text,sizeof(text)));
    TEST_ASSERT_EQUAL(0,message("",sum,text,sizeof(text)));
    TEST_ASSERT_EQUAL(0,message(nullptr,sum,text,sizeof(text)));
    TEST_ASSERT_EQUAL(0,message("0.7.1",sum,text,80));
    char first[128], second[128];
    message("0.7.1",sum,first,sizeof(first));
    message("0.7.2",sum,second,sizeof(second));
    TEST_ASSERT_TRUE(strcmp(first,second)!=0);
    uint8_t bytes[4];
    TEST_ASSERT_EQUAL(2,unhex("3045",bytes,sizeof(bytes)));
    TEST_ASSERT_EQUAL_HEX8(0x45,bytes[1]);
    TEST_ASSERT_EQUAL(0,unhex("304",bytes,sizeof(bytes)));
    TEST_ASSERT_EQUAL(0,unhex("",bytes,sizeof(bytes)));
    TEST_ASSERT_EQUAL(0,unhex("3045022100",bytes,sizeof(bytes)));
    TEST_ASSERT_EQUAL(0,unhex("30zz",bytes,sizeof(bytes)));
    TEST_ASSERT_EQUAL(0,unhex(nullptr,bytes,sizeof(bytes)));

    TEST_ASSERT_TRUE(allowed("https://example.com/m.json",false));
    TEST_ASSERT_FALSE(allowed("http://example.com/m.json",false));
    TEST_ASSERT_TRUE(allowed("http://example.com/m.json",true));
    TEST_ASSERT_FALSE(allowed("ftp://example.com/m.json",true));
    TEST_ASSERT_FALSE(allowed(nullptr,true));

    char url[64];
    TEST_ASSERT_TRUE(resolve("https://example.com/clock/manifest.json","070-app.bin",url,sizeof(url)));
    TEST_ASSERT_EQUAL_STRING("https://example.com/clock/070-app.bin",url);
    TEST_ASSERT_TRUE(resolve("https://example.com","app.bin",url,sizeof(url)));
    TEST_ASSERT_EQUAL_STRING("https://example.com/app.bin",url);
    TEST_ASSERT_TRUE(resolve("https://example.com/m.json","https://cdn.example.net/a.bin",url,sizeof(url)));
    TEST_ASSERT_EQUAL_STRING("https://cdn.example.net/a.bin",url);
    TEST_ASSERT_FALSE(resolve("https://example.com/clock/m.json","../other/app.bin",url,sizeof(url)));
    TEST_ASSERT_FALSE(resolve("https://example.com/clock/m.json","/app.bin",url,sizeof(url)));
    TEST_ASSERT_FALSE(resolve("https://example.com/clock/m.json","",url,sizeof(url)));
    TEST_ASSERT_FALSE(resolve("https://example.com/clock/m.json","app.bin",url,30));
    TEST_ASSERT_EQUAL_STRING("",url);
    // A resolved link is still checked: a manifest cannot downgrade to HTTP.
    TEST_ASSERT_TRUE(resolve("https://example.com/m.json","http://example.com/a.bin",url,sizeof(url)));
    TEST_ASSERT_FALSE(allowed(url,false));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(usbSetup);
    RUN_TEST(nightBacklight);
    RUN_TEST(touchMenu);
    RUN_TEST(wifiPortal);
    RUN_TEST(dailyAlarm);
    RUN_TEST(manualTime);
    RUN_TEST(batteryClock);
    RUN_TEST(wifiUpdates);
    RUN_TEST(twelveHour);
    RUN_TEST(automaticOffsets);
    RUN_TEST(lookupRetries);
    RUN_TEST(zoneMenu);
    RUN_TEST(nightMode);
    RUN_TEST(languages);
    RUN_TEST(weatherOnTheFace);
    RUN_TEST(timerAndStopwatch);
    RUN_TEST(updateWatch);
    RUN_TEST(touchCalibration);
    RUN_TEST(alarmDaysAndSnooze);
    RUN_TEST(outlinedClock);
    RUN_TEST(headerFormat);
    RUN_TEST(staggeredExits);
    RUN_TEST(crowdedEntrances);
    RUN_TEST(ladderTransfers);
    RUN_TEST(everyMinute);
    RUN_TEST(clockCorrections);
    RUN_TEST(ladderDemo);
    RUN_TEST(digits);
    RUN_TEST(transitions);
    RUN_TEST(rollovers);
    RUN_TEST(geometry);
    RUN_TEST(liveReading);
    RUN_TEST(slimmerBars);
#ifndef _WIN32
    RUN_TEST(daylightSaving);
#endif
    return UNITY_END();
}
