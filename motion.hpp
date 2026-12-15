#pragma once
#include <cstdint>
#include <cmath>

struct Tween {
    using Time=std::uint64_t;
    double from=0,to=0;
    Time start=0,duration=0;
    double value(Time now) const {
        if(!duration||now-start>=duration)return to;
        double t=double(now-start)/duration;
        return from+(to-from)*t*t*(3-2*t);
    }
    void run(double a,double b,Time now,Time ms){
        *this={a,b,now,a==b?0:ms};
    }
    void aim(double b,Time now,Time ms){
        if(to!=b)run(value(now),b,now,ms);
    }
    bool advance(Time now,bool enabled=true){
        if(!enabled||now-start>=duration)duration=0;
        return duration!=0;
    }
};
inline int inset(double weight){return int(std::lround(4*(1-weight)));}
