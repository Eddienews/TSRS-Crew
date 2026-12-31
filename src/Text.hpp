#pragma once
#include <TFT_eSPI.h>
#include "Lang.hpp"

// Draws text in the built-in font with the accents Portuguese and Spanish
// need. It follows the display's text size, colours and datum, as
// drawString does.
namespace text {
template<class Canvas>
void draw(Canvas &lcd,const char *words,int x,int y) {
    const int size=lcd.textsize, datum=lcd.getTextDatum();
    const uint32_t ink=lcd.textcolor, paper=lcd.textbgcolor;
    if(datum<9) {
        x-=(datum%3)*lang::length(words)*6*size/2;
        y-=(datum/3)*8*size/2;
    }
    while(*words) {
        const lang::Glyph glyph=lang::next(words);
        lcd.drawChar(x,y,glyph.letter,ink,paper,size);
        if(glyph.mark!=lang::Plain) {
            // The dot of an i makes way for its accent.
            if(glyph.letter=='i' && ink!=paper) lcd.fillRect(x,y,5*size,2*size,paper);
            const lang::Dots dots=lang::dots(glyph.mark);
            const uint8_t rows[]={dots.top,dots.under,dots.below};
            for(int row=0;row<3;++row) for(int column=0;column<5;++column)
                if(rows[row]>>(4-column)&1)
                    lcd.fillRect(x+column*size,y+(row<2 ? row : 7)*size,size,size,ink);
        }
        x+=6*size;
    }
}

// Translates, then draws.
template<class Canvas>
void say(Canvas &lcd,const char *english,int x,int y) { draw(lcd,lang::tr(english),x,y); }
}
