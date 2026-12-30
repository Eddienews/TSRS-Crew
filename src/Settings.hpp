#pragma once
#include <Preferences.h>
#include "ClockConfig.hpp"
#include "MenuModel.hpp"

// Choices made on the touch menu. They survive firmware updates over USB.
namespace settings {
static menu::Settings now;

inline void load() {
    now=menu::Settings{};
    now.date=uint8_t(clockcfg::dateformat); // Build default until the owner picks.
    Preferences prefs;
    menu::Settings saved;
    if(prefs.begin("crew-set",false) && prefs.getBytesLength("v1")==sizeof(saved) &&
       prefs.getBytes("v1",&saved,sizeof(saved))==sizeof(saved) && menu::valid(saved))
        now=saved;
}

inline bool save() {
    Preferences prefs;
    return prefs.begin("crew-set",false) && prefs.putBytes("v1",&now,sizeof(now))==sizeof(now);
}
}
