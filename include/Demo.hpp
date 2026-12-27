#pragma once
#include "Segments.hpp"

namespace demo {
constexpr unsigned period = 15000;
constexpr auto start = scene::format(0,8);
constexpr auto finish = scene::format(0,9);
constexpr auto change = scene::diff(start.digits[3],finish.digits[3]);
static_assert(change.removed == (1 << scene::E) && !change.added,"Only E moves");

struct Pose {
    int x, feet, step;
    float lift;
    bool carrying;
    scene::Point offset;
};

inline float ease(int t, int begin, int duration) {
    if (t <= begin) return 0;
    if (t >= begin+duration) return 1;
    float f = float(t-begin)/duration;
    return f*f*(3-2*f);
}

inline Pose pose(unsigned elapsed) {
    int t = elapsed % period;
    float enter = ease(t,600,2300), exit = ease(t,10000,2600);
    float up = ease(t,4700,2000), down = ease(t,7900,2100);
    int x = 229 + int(106*(1-enter+exit));
    int feet = 215 - int(59*(up-down)+0.5f);
    bool walking = (enter>0 && enter<1) || (exit>0 && exit<1);
    bool climbing = (up>0 && up<1) || (down>0 && down<1);
    int step = walking || climbing ? ((t/180)%2 ? 1 : -1) : 0;
    float pull = ease(t,7000,800);
    // E starts centred at (252,136). Lift it clear before descending.
    return {x,feet,step,ease(t,2900,1600),t>=7000,
            {x-229-int(9*pull),feet-156-int(4*pull)}};
}
}
