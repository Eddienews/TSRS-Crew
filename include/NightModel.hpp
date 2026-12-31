#pragma once
#include <stdint.h>

// Night mode rules, free of Arduino calls for host tests. Between two hours
// each day the screen is dimmed or switched off. A screen that is off lights
// for a short while when touched.
namespace nightmodel {
enum Mode : uint8_t { Off, Dim, Dark };
constexpr uint32_t wakeMs=10000;

// The hours from one up to, not including, the other. The span may pass
// midnight. Equal hours mean no span.
constexpr bool within(int hour,int from,int until) {
    return from<until ? hour>=from && hour<until :
           from>until ? hour>=from || hour<until : false;
}

// The backlight setting to use: 0 follows the sensor, 1 bright, 2 dim, 3 off.
constexpr uint8_t light(uint8_t chosen,uint8_t mode,bool inside,bool awake) {
    return !inside || mode==Off ? chosen : mode==Dim || awake ? 2 : 3;
}
}
