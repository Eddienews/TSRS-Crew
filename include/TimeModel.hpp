#pragma once
#include <stdint.h>
#include <time.h>

// Setting the clock by hand, free of Arduino calls for host tests.
namespace timemodel {
// The system clock on this platform stops in January 2038.
constexpr int firstYear=2025, lastYear=2037;
struct Wall { int year=firstYear, month=1, day=1, hour=12, minute=0, second=0; };
enum Field : uint8_t { Hour, Minute, Day, Month, Year };

inline bool leap(int year) { return year%4==0 && (year%100!=0 || year%400==0); }
inline int daysIn(int year,int month) {
    static const uint8_t days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return month==2 && leap(year) ? 29 : days[month-1];
}
inline bool valid(const Wall &w) {
    return w.year>=firstYear && w.year<=lastYear && w.month>=1 && w.month<=12 &&
           w.day>=1 && w.day<=daysIn(w.year,w.month) && w.hour>=0 && w.hour<24 &&
           w.minute>=0 && w.minute<60 && w.second>=0 && w.second<60;
}

// Seconds since 1970 if the wall time were UTC.
inline int64_t flat(const Wall &w) {
    int64_t y=w.year-(w.month<=2), era=(y>=0 ? y : y-399)/400, yoe=y-era*400;
    int64_t doy=(153*(w.month+(w.month>2 ? -3 : 9))+2)/5+w.day-1;
    int64_t days=era*146097+yoe*365+yoe/4-yoe/100+doy-719468;
    return days*86400+w.hour*3600+w.minute*60+w.second;
}
inline Wall fromFlat(int64_t seconds) {
    int64_t days=seconds/86400, rest=seconds%86400;
    if(rest<0) { rest+=86400; --days; }
    days+=719468;
    int64_t era=(days>=0 ? days : days-146096)/146097, doe=days-era*146097;
    int64_t yoe=(doe-doe/1460+doe/36524-doe/146096)/365, doy=doe-(365*yoe+yoe/4-yoe/100);
    int64_t mp=(5*doy+2)/153;
    Wall w;
    w.day=int(doy-(153*mp+2)/5+1);
    w.month=int(mp<10 ? mp+3 : mp-9);
    w.year=int(yoe+era*400+(w.month<=2));
    w.hour=int(rest/3600);
    w.minute=int(rest%3600/60);
    w.second=int(rest%60);
    return w;
}
inline Wall of(const tm &t) {
    Wall w;
    w.year=t.tm_year+1900; w.month=t.tm_mon+1; w.day=t.tm_mday;
    w.hour=t.tm_hour; w.minute=t.tm_min; w.second=t.tm_sec;
    return w;
}

// Each field turns on its own, as on a bedside clock: 23 hours goes to 0
// without moving the date. A new minute starts at zero seconds, so the clock
// can be matched to another one. Days are held inside the month.
inline void step(Wall &w,Field field,int by) {
    if(field==Hour) w.hour=(w.hour+24+by%24)%24;
    else if(field==Minute) {
        w.minute=(w.minute+60+by%60)%60;
        w.second=0;
    } else if(field==Month) w.month=(w.month-1+12+by%12)%12+1;
    else if(field==Year) {
        w.year+=by;
        if(w.year<firstYear) w.year=firstYear;
        if(w.year>lastYear) w.year=lastYear;
    }
    const int days=daysIn(w.year,w.month);
    if(field==Day) w.day=(w.day-1+days+by%days)%days+1;
    else if(w.day>days) w.day=days;
}

// The UTC second at which local(utc) shows the given wall time. local is
// whatever turns UTC into the time on the clock face, daylight saving
// included. A wall time skipped by a daylight saving change lands beside it.
template<class Local>
int64_t utc(const Wall &w,Local local) {
    const int64_t want=flat(w);
    int64_t guess=want;
    for(int pass=0;pass<3;++pass) guess+=want-flat(local(guess));
    return guess;
}
}
