#pragma once
#include <initializer_list>
#include "Crew.hpp"
#include "Themes.hpp"

// Draws one worker. Free of Arduino calls, so tools/crew-preview.cpp shows
// exactly what the clock will.
namespace drawn {
inline const themes::Outfit &member(const themes::Outfit &crew,int index) {
    return crew.teamSize ? crew.team[index%crew.teamSize] : crew;
}

// Runs of one ink become one rectangle.
template<class Box>
void picture(const themes::Art &art,const uint16_t *inks,int left,int top,bool mirror,Box box) {
    for(int row=0;row<art.height;++row) {
        const char *line=art.rows+row*art.width;
        for(int from=0,to;from<art.width;from=to) {
            for(to=from+1;to<art.width && line[to]==line[from];++to);
            if(line[from]!='.') box(mirror ? left+art.width-to : left+from,top+row,to-from,1,inks[line[from]-'a']);
        }
    }
}

template<class Box,class Line>
void worker(const crew::Pose &p,const themes::Outfit &o,int top,int band,Box box,Line line) {
    int x=p.x,y=p.feet;
    if(x<-20 || x>340 || y<top || y-34>=top+band) return;
    const bool own=o.head==themes::Drawn, left=p.direction<0;
    if(own) picture(o.tail,o.inks,left ? x+6 : x-6-o.tail.width,y-7-o.tail.height,left,box);
    for(int s : {-1,1}) {
        int f=y-(p.step*s>0?3:0);
        int leg=x+s*3+(y==p.ground?s*p.step:0);
        box(leg-2,y-9,4,f-y+9,o.legs);
        box(leg-2+(p.direction<0?-1:0),f-2,5,3,o.shoe);
        box(leg-2,f-2,4,1,o.sock);
    }
    y-=p.step==1;
    box(x-6,y-17,12,11,o.line);
    box(x-5,y-17,10,9,o.torso);
    for(int s : {-3,2}) box(x+s,y-16,2,8,o.stripe);
    box(x-5,y-12,10,2,o.belt);
    if(own) {
        picture(o.badge,o.inks,x-o.badge.width/2,y-12-o.badge.height/2,left,box);
        picture(o.art,o.inks,x-o.art.width/2+p.direction,y-17-o.art.height,left,box);
    } else box(x-5,y-24,10,7,o.line);
    if(o.head==themes::Helmet) {
        // A wide visor inside a round helmet, with a glint on the leading side.
        box(x-6,y-28,12,10,o.hat);
        box(x-4,y-30,8,2,o.hat);
        box(x-4+p.direction,y-26,8,6,o.face);
        box(x+3*p.direction-1,y-25,2,2,o.eye);
        box(x-6,y-19,12,2,o.brim);
    } else if(!own) {
        box(x-4+p.direction,y-23,8,5,o.face);
        if(o.head==themes::Antenna) {
            // Two lit eyes, a flat head and a short aerial.
            for(int s : {-2,2}) box(x+p.direction+s-1,y-22,2,2,o.eye);
            box(x-5,y-27,10,3,o.hat);
            box(x-1,y-29,2,2,o.brim);
            box(x-2,y-31,4,2,o.shine);
        } else {
            box(x+2*p.direction-1,y-23,2,3,o.eye);
            box(x-5,y-27,10,4,o.hat);
            box(x-3,y-29,6,3,o.hat);
            box(x-1,y-28,2,3,o.shine);
            box(x-6+p.direction,y-25,12,2,o.brim);
        }
    }
    for(int s : {-1,1}) {
        int hand=p.carrying?y-17:(y<p.ground?y-16+s*p.step*4:y-12+s*p.step);
        int end=x+7*s;
        if(s*p.reach>0) {
            end+=p.reach;
            hand=y-19;
        }
        for(int k=0;k<3;++k)
            line(x+4*s,y-16+k,end,hand+k,o.arm);
        box(end-1,hand,3,3,o.hand);
    }
}
}
