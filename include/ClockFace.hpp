#pragma once
#include "Segments.hpp"
#include <time.h>

namespace scene {
// First Sunday in October at 02:00 standard until first Sunday in April at 03:00 daylight.
constexpr char sydney[] = "AEST-10AEDT,M10.1.0/2,M4.1.0/3";
// The zone used until the network names one, and when it cannot.
#ifdef CREW_TOUCH_MENU
constexpr char fallbackZone[] = "EST5EDT,M3.2.0,M11.1.0";
constexpr char fallbackName[] = "America/New_York";
// Google allows its time service in products. The NTP Pool does not allow its
// plain names as a product default, and Google advises against mixing the two.
constexpr char fallbackNtp[] = "time.google.com", secondNtp[] = "time2.google.com";
constexpr char thirdNtp[] = "time3.google.com";
constexpr char fallbackPending[] = "New York until confirmed", fallbackLog[] = "New York fallback";
#else
constexpr char fallbackZone[] = "AEST-10AEDT,M10.1.0/2,M4.1.0/3";
constexpr char fallbackName[] = "Australia/Sydney", fallbackNtp[] = "au.pool.ntp.org";
constexpr char secondNtp[] = "pool.ntp.org", thirdNtp[] = "time.google.com";
constexpr char fallbackPending[] = "Sydney until confirmed", fallbackLog[] = "Sydney fallback";
#endif
// 12-hour faces leave the tens place empty before ten o'clock.
inline Face format12(unsigned hour, unsigned minute) {
    unsigned h=hour%12 ? hour%12 : 12;
    Face face=format(h,minute);
    if(h<10) face.digits[0]=0;
    return face;
}
struct Reading {
    Face face;
    bool dots;
};
inline Reading reading(const tm &local) {
    return {format(local.tm_hour, local.tm_min), local.tm_sec % 2 == 0};
}
}
