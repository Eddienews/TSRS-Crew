#pragma once
#include <stdint.h>

// Settings menu layout and touch mapping, free of Arduino calls for host tests.
namespace menu {
struct Settings {
    uint8_t twelveHour=0; // 0 = 24-hour, 1 = 12-hour
    uint8_t date=0;       // 0 = dd/mm/yyyy, 1 = mm/dd/yyyy, 2 = yyyy-mm-dd
    uint8_t light=0;      // 0 = follow the sensor, 1 = always bright, 2 = always dim
};
inline bool valid(const Settings &s) { return s.twelveHour<2 && s.date<3 && s.light<3; }
inline bool same(const Settings &a,const Settings &b) {
    return a.twelveHour==b.twelveHour && a.date==b.date && a.light==b.light;
}

// A 40-pixel title, four 40-pixel rows and a 40-pixel bar holding Done.
// Wifi is an action, not a value: it restarts the clock into Wi-Fi setup.
enum Target : int8_t { None=-1, Hours, Date, Light, Wifi, Done };
constexpr int titleHeight=40, rowHeight=40, rows=4;
inline Target hit(int x,int y) {
    if(x<0 || x>=320 || y<titleHeight || y>=240) return None;
    int row=(y-titleHeight)/rowHeight;
    return row<rows ? Target(row) : Done;
}

inline void advance(Settings &s,Target target) {
    if(target==Hours) s.twelveHour=(s.twelveHour+1)%2;
    else if(target==Date) s.date=(s.date+1)%3;
    else if(target==Light) s.light=(s.light+1)%3;
}

inline const char *label(Target target) {
    return target==Hours ? "Hours" : target==Date ? "Date" : target==Light ? "Light" : "Wi-Fi";
}

inline const char *value(const Settings &s,Target target) {
    static const char *const hours[]={"24-hour","12-hour"};
    static const char *const dates[]={"DD/MM/YYYY","MM/DD/YYYY","YYYY-MM-DD"};
    static const char *const lights[]={"Auto","Bright","Dim"};
    return target==Hours ? hours[s.twelveHour] : target==Date ? dates[s.date] :
           target==Light ? lights[s.light] : "Set up";
}
}

namespace touchmap {
// Raw controller readings at the screen edges. An axis runs backwards when
// its first value is the larger one.
struct Calibration {
    int left,right,top,bottom;
    bool swapped; // The controller's X channel follows the screen's vertical axis.
};
struct Point { int x,y; };

inline int scale(int raw,int from,int to,int size) {
    int v=(raw-from)*(size-1)/(to-from);
    return v<0 ? 0 : v>=size ? size-1 : v;
}

inline Point screen(int rawX,int rawY,Calibration c) {
    return {scale(c.swapped?rawY:rawX,c.left,c.right,320),
            scale(c.swapped?rawX:rawY,c.top,c.bottom,240)};
}
}
