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
    // Each release appended fields. Fields a record lacks keep their defaults.
    struct { const char *key; size_t size; } records[]={{"v9",sizeof(now)},{"v8",16},{"v7",15},{"v6",14},{"v5",13},{"v4",11},{"v3",8},{"v2",5},{"v1",3}};
    for(const auto &record : records) {
        menu::Settings saved=now;
        if(!prefs.isKey(record.key) || prefs.getBytesLength(record.key)!=record.size ||
           prefs.getBytes(record.key,&saved,record.size)!=record.size) continue;
        if(menu::valid(saved)) now=saved;
        break;
    }
    lang::now=now.language;
}

// The last time set by hand, as timemodel::flat(). The board has no clock
// battery, so this only gives the menu a nearby starting point after a
// power cut.
inline int64_t savedClock() {
    Preferences prefs;
    return prefs.begin("crew-set",false) ? prefs.getLong64("clock",0) : 0;
}
inline bool saveClock(int64_t flat) {
    Preferences prefs;
    return prefs.begin("crew-set",false) && prefs.putLong64("clock",flat)==sizeof(flat);
}

// Local time minus UTC, in seconds, as the network last gave it. A clock
// started from its battery module uses this until the network answers.
inline long savedOffset() {
    Preferences prefs;
    return prefs.begin("crew-set",false) ? prefs.getLong("offset",0) : 0;
}
inline bool saveOffset(long offset) {
    Preferences prefs;
    return prefs.begin("crew-set",false) && prefs.putLong("offset",offset)==sizeof(int32_t);
}

// The time zone picked on the menu, by its name in zones::table. Empty means
// automatic. Kept by name so that the list can change between releases.
inline void savedZone(char *name,size_t size) {
    Preferences prefs;
    name[0]=0;
    if(prefs.begin("crew-set",false) && prefs.isKey("zone")) prefs.getString("zone",name,size);
}
inline bool saveZone(const char *name) {
    Preferences prefs;
    if(!prefs.begin("crew-set",false)) return false;
    if(!name[0]) return !prefs.isKey("zone") || prefs.remove("zone");
    return prefs.putString("zone",name)==strlen(name);
}

inline bool save() {
    Preferences prefs;
    return prefs.begin("crew-set",false) && prefs.putBytes("v9",&now,sizeof(now))==sizeof(now);
}
}
