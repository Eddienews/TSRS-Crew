// Draws the clock on a computer, with the same worker and animation code as
// the firmware. Usage: crew-preview scene <crew> <theme> <from> <to> <seed>
// or crew-preview sheet <crew>. Writes raw RGB frames of 320x240 to stdout.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include "../include/Worker.hpp"
#include "../include/Segments.hpp"
using scene::Point;
static uint16_t screen[240][320];
static const themes::Palette *look;
static void dot(int x,int y,uint16_t c) { if(x>=0 && y>=0 && x<320 && y<240) screen[y][x]=c; }
static void box(int x,int y,int w,int h,uint16_t c) { for(int j=0;j<h;++j) for(int i=0;i<w;++i) dot(x+i,y+j,c); }
static void line(int x0,int y0,int x1,int y1,uint16_t c) {
    int dx=abs(x1-x0),dy=-abs(y1-y0),sx=x0<x1?1:-1,sy=y0<y1?1:-1,e=dx+dy;
    for(;;) { dot(x0,y0,c); if(x0==x1 && y0==y1) break; int d=2*e; if(d>=dy) { e+=dy; x0+=sx; } if(d<=dx) { e+=dx; y0+=sy; } }
}
static void bar(const Point *v,int x,int y) {
    int lo=999,hi=-999; for(int i=0;i<6;++i) { lo=std::min(lo,v[i].y); hi=std::max(hi,v[i].y); }
    for(int r=lo;r<=hi;++r) { float a=1e9f,b=-1e9f; 
        for(int i=0;i<6;++i) {
            Point p=v[i],q=v[(i+1)%6];
            if(p.y==q.y) { if(p.y==r) { a=std::min(a,(float)std::min(p.x,q.x)); b=std::max(b,(float)std::max(p.x,q.x)); } continue; }
            if(r<std::min(p.y,q.y) || r>std::max(p.y,q.y)) continue;
            float f=p.x+(q.x-p.x)*float(r-p.y)/(q.y-p.y); a=std::min(a,f); b=std::max(b,f); }
        for(int i=(int)roundf(a);i<=(int)roundf(b);++i) dot(x+i,y+r,look->fill); }
    for(int i=0;i<6;++i) line(x+v[i].x,y+v[i].y,x+v[(i+1)%6].x,y+v[(i+1)%6].y,look->edge);
}
static void send() { for(auto &r : screen) for(uint16_t c : r) { unsigned char p[3]={(unsigned char)((c>>11)*255/31),(unsigned char)(((c>>5)&63)*255/63),(unsigned char)((c&31)*255/31)}; fwrite(p,1,3,stdout); } }
static void person(const crew::Pose &p,const themes::Outfit &o) { drawn::worker(p,o,0,240,box,line); }
int main(int n,char **a) {
    const themes::Outfit *suit=nullptr; for(const auto &o : themes::outfits) if(n>2 && !strcmp(o.name,a[2])) suit=&o;
    if(!suit) { fprintf(stderr,"No crew named %s\n",n>2?a[2]:""); return 1; }
    if(!strcmp(a[1],"sheet")) { // Every pose on every background
        look=themes::palettes; for(int t=0;t<4;++t) { box(t*80,0,80,240,themes::palettes[t].paper);
            for(int k=0;k<5;++k) { int f=44+46*k,x=t*80; box(x,f,80,1,themes::palettes[t].rail);
                person(crew::Pose{x+18,f,f,f+(k==4),1,k%3-1,k==3,{0,0},0,0},drawn::member(*suit,k)); person(crew::Pose{x+57,f,f,f+(k==4),-1,(k+1)%3-1,k==3,{0,0},0,k==2?-6:0},drawn::member(*suit,k+1)); } }
        send(); return 0; }
    look=&themes::palettes[atoi(a[3])]; int from=atoi(a[4]),to=atoi(a[5]); crew::Plan plan; plan.make(scene::format(from/100,from%100),scene::format(to/100,to%100),strtoul(a[6],nullptr,10));
    for(int t=-1000;t<plan.finish+400;t+=33) { box(0,0,320,240,look->paper); auto face=plan.stationary(t);
        for(int d=0;d<4;++d) for(int i=0;i<7;++i) if(face.digits[d]&(1<<i)) bar(scene::crewBars[i],scene::origins[d],65);
        if(((t+60000)/1000)%2==0) for(int y : {100,130}) for(int j=-4;j<=4;++j) for(int i=-4;i<=4;++i) if(i*i+j*j<=18) dot(160+i,y+j,i*i+j*j<=10?look->fill:look->edge);
        box(0,225,320,2,look->rail); for(int x=0;x<320;x+=16) for(int k=0;k<4;++k) box(x+3-k,228+k,8,1,look->hatch);
        crew::Pose q[28]; for(int i=0;i<plan.count;++i) q[i]=crew::pose(plan,i,t);
        for(int i=0;i<plan.count;++i) if(q[i].ladder<q[i].ground) { int x=plan.jobs[i].ladderX(); for(int s : {-7,7}) box(x+s,q[i].ladder,2,q[i].ground-q[i].ladder,look->rail); for(int y=q[i].ground-5;y>=q[i].ladder;y-=9) box(x-5,y,12,2,look->rail); }
        for(int l=2;l>=0;--l) for(int i=0;i<plan.count;++i) if(plan.jobs[i].lane==l) { const auto &p=q[i];
            if(p.carrying) { float c=cosf(p.angle),s=sinf(p.angle); const Point h[]={{-16,-5},{16,-5},{21,0},{16,4},{-16,4},{-21,0}}; Point v[6]; for(int k=0;k<6;++k) v[k]={p.load.x+int(roundf(c*h[k].x-s*h[k].y)),p.load.y+int(roundf(s*h[k].x+c*h[k].y))}; bar(v,0,0); }
            person(p,drawn::member(*suit,i)); }
        send(); }
}
