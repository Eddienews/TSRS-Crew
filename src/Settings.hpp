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
    if(!prefs.begin("crew-set",false)) return;
    // "v1" held the first three fields. Later fields keep their defaults.
    menu::Settings saved=now;
    for(const char *key : {"v2","v1"}) {
        const size_t size=key[1]=='2' ? sizeof(saved) : 3;
        if(prefs.getBytesLength(key)!=size || prefs.getBytes(key,&saved,size)!=size) continue;
        if(menu::valid(saved)) now=saved;
        return;
    }
}

inline bool save() {
    Preferences prefs;
    return prefs.begin("crew-set",false) && prefs.putBytes("v2",&now,sizeof(now))==sizeof(now);
}
}
