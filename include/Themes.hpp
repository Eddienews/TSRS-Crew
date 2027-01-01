#pragma once
#include <stdint.h>

// Colour schemes and worker outfits, as 16-bit display colours.
namespace themes {
constexpr uint16_t rgb(unsigned r,unsigned g,unsigned b) {
    return uint16_t((r>>3)<<11 | (g>>2)<<5 | (b>>3));
}

struct Palette {
    const char *name;
    uint16_t paper;      // Background
    uint16_t fill, edge; // Clock bars and their outline
    uint16_t text;       // Small time and date
    uint16_t rail, hatch;// Ladders, floor line and floor texture
    uint16_t good, busy, alt, idle; // Wi-Fi symbol: joined, joining (two beats), offline
};

constexpr Palette palettes[]={
    {"Site",  0x10e4, 0xffff, 0x3fee, 0xffff, 0x7410, 0x62e5, 0x3fee, 0xfba0, 0xff05, 0x7410},
    {"Amber", rgb(20,14,8), rgb(255,184,40), rgb(196,96,0), rgb(255,214,140),
              rgb(132,92,48), rgb(92,62,30), rgb(255,184,40), rgb(255,96,32), rgb(255,230,120), rgb(110,84,56)},
    {"Ice",   rgb(8,14,40), rgb(222,246,255), rgb(40,160,255), rgb(200,232,255),
              rgb(84,108,156), rgb(52,68,108), rgb(72,220,255), rgb(255,160,60), rgb(255,232,120), rgb(84,100,140)},
    {"Paper", rgb(238,232,218), rgb(36,38,40), rgb(206,84,44), rgb(36,38,40),
              rgb(140,134,124), rgb(176,168,154), rgb(24,140,84), rgb(206,84,44), rgb(150,110,20), rgb(160,154,144)},
};
constexpr unsigned paletteCount=sizeof(palettes)/sizeof(palettes[0]);

enum Head : uint8_t { HardHat, Antenna, Helmet, Drawn };

// A small picture, one character a pixel: '.' is clear, and 'a' onward are
// the inks. It faces right and is mirrored for a worker facing left.
struct Art { uint8_t width, height; const char *rows; };

struct Outfit {
    const char *name;
    Head head;
    uint16_t legs, shoe, sock;          // Trousers, boot, boot trim
    uint16_t line;                      // Outline behind body and head
    uint16_t torso, stripe, belt;       // Jacket, two vertical marks, waist band
    uint16_t face, eye;
    uint16_t hat, shine, brim;          // Headgear, its highlight, its rim
    uint16_t arm, hand;
    // Crews from crews/*.json draw their own head, and may add a tail and a
    // badge on the chest. Their members may differ, as cats do.
    Art art, tail, badge;
    const uint16_t *inks;
    const Outfit *team;
    uint8_t teamSize;
};
}
#include "CustomCrews.hpp" // Written by tools/make-crew.py
namespace themes {

constexpr Outfit outfits[]={
    {"Builders", HardHat, 0x2b71, 0x0842, 0xe73c, 0x0842, 0xfba0, 0xff05, 0xe73c,
     0xfe0f, 0x0842, 0xff05, 0xfff4, 0xfba0, 0x2b71, 0xe73c},
    {"Robots", Antenna, rgb(120,132,148), rgb(40,46,56), rgb(90,230,255), rgb(28,32,40),
     rgb(168,180,196), rgb(90,230,255), rgb(70,80,96),
     rgb(24,28,36), rgb(90,230,255), rgb(168,180,196), rgb(255,90,70), rgb(120,132,148),
     rgb(120,132,148), rgb(90,230,255)},
    {"Astronauts", Helmet, rgb(226,230,236), rgb(120,128,140), rgb(240,96,48), rgb(52,58,70),
     rgb(240,243,247), rgb(48,120,220), rgb(170,178,190),
     rgb(36,44,72), rgb(150,200,255), rgb(240,243,247), rgb(255,255,255), rgb(170,178,190),
     rgb(226,230,236), rgb(170,178,190)},
    CUSTOM_CREWS
};
constexpr unsigned outfitCount=sizeof(outfits)/sizeof(outfits[0]);
}
