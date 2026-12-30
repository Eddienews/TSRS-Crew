#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>

// CYD boards ship with either controller and USB cannot tell them apart.
// ST7789 parts answer RDDID (0x04) with 85 85 52 (ST7789V) or 81 81 b3
// (ST7789V2/VW, seen on a dual-USB CYD). Anything else is treated as ILI9341,
// which is the driver TFT_eSPI is compiled for in this build.
namespace panelid {
enum Kind : uint8_t { ILI9341, ST7789 };
static Kind kind=ILI9341;
static uint32_t rawMiso=0, rawMosi=0;

inline const char *name() { return kind==ST7789 ? "ST7789" : "ILI9341"; }

inline void sendCommand(uint8_t command) {
    digitalWrite(TFT_DC,LOW);
    pinMode(TFT_MOSI,OUTPUT);
    for(int bit=7;bit>=0;--bit) {
        digitalWrite(TFT_MOSI,(command>>bit)&1);
        digitalWrite(TFT_SCLK,HIGH);
        delayMicroseconds(1);
        digitalWrite(TFT_SCLK,LOW);
    }
    digitalWrite(TFT_DC,HIGH);
}

inline bool known(uint32_t id) { return id==0x858552 || id==0x8181b3; }

inline bool matches(uint32_t raw) {
    // The reply follows one dummy clock. Accept a byte-aligned reply too.
    return known((raw>>7)&0xffffff) || known(raw>>8);
}

// Bit-banged before TFT_eSPI claims the bus, so no driver state is involved.
// Some modules return data on the shared data line instead of MISO: sample both.
inline void detect() {
    pinMode(TFT_CS,OUTPUT);
    digitalWrite(TFT_CS,HIGH);
    pinMode(TFT_DC,OUTPUT);
    pinMode(TFT_SCLK,OUTPUT);
    digitalWrite(TFT_SCLK,LOW);
    pinMode(TFT_MISO,INPUT);

    digitalWrite(TFT_CS,LOW);
    sendCommand(0x01); // Software reset gives a known state after a warm restart.
    digitalWrite(TFT_CS,HIGH);
    delay(150);

    digitalWrite(TFT_CS,LOW);
    sendCommand(0x04);
    pinMode(TFT_MOSI,INPUT);
    rawMiso=rawMosi=0;
    for(int bit=0;bit<32;++bit) {
        digitalWrite(TFT_SCLK,HIGH);
        delayMicroseconds(1);
        rawMiso=rawMiso<<1 | uint32_t(digitalRead(TFT_MISO));
        rawMosi=rawMosi<<1 | uint32_t(digitalRead(TFT_MOSI));
        digitalWrite(TFT_SCLK,LOW);
        delayMicroseconds(1);
    }
    digitalWrite(TFT_CS,HIGH);
    kind=matches(rawMiso) || matches(rawMosi) ? ST7789 : ILI9341;
}

inline void send(TFT_eSPI &lcd,uint8_t command,std::initializer_list<uint8_t> data={}) {
    lcd.writecommand(command);
    for(uint8_t value : data) lcd.writedata(value);
}

// Call after TFT_eSPI::init(). Its ILI9341 sequence leaves an ST7789 ignoring
// pixel writes, so reset the controller and apply ST7789V register settings.
inline void init(TFT_eSPI &lcd) {
    if(kind!=ST7789) return;
    send(lcd,0x01);
    delay(150);
    send(lcd,0x11);
    delay(120);
    send(lcd,0x13);
    send(lcd,0xb6,{0x0a,0x82});
    send(lcd,0xb0,{0x00,0xe0});
    send(lcd,0x3a,{0x55});
    delay(10);
    send(lcd,0xb2,{0x0c,0x0c,0x00,0x33,0x33});
    send(lcd,0xb7,{0x35});
    send(lcd,0xbb,{0x28});
    send(lcd,0xc0,{0x0c});
    send(lcd,0xc2,{0x01,0xff});
    send(lcd,0xc3,{0x10});
    send(lcd,0xc4,{0x20});
    send(lcd,0xc6,{0x0f});
    send(lcd,0xd0,{0xa4,0xa1});
    send(lcd,0xe0,{0xd0,0x00,0x02,0x07,0x0a,0x28,0x32,0x44,0x42,0x06,0x0e,0x12,0x14,0x17});
    send(lcd,0xe1,{0xd0,0x00,0x02,0x07,0x0a,0x28,0x31,0x54,0x47,0x0e,0x1c,0x17,0x1b,0x1e});
    send(lcd,0x20); // Matches TFT_INVERSION_OFF in Panel.h.
    delay(120);
    send(lcd,0x29);
    delay(120);
}

// Call after every TFT_eSPI::setRotation(). The two controllers mirror the
// landscape axes differently. Width and height already agree.
inline void rotate(TFT_eSPI &lcd) {
    if(kind!=ST7789) return;
    const uint8_t order=0x08; // BGR, as TFT_RGB_ORDER in Panel.h.
    const uint8_t madctl[]={0x00,0x60,0xc0,0xa0};
    send(lcd,0x36,{uint8_t(madctl[lcd.getRotation()&3] | order)});
}
}
