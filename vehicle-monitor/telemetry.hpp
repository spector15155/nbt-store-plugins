#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

namespace vm {
typedef uint64_t Time;
enum Signal { Speed, Rpm, Pedal, Throttle, Load, Map, Oil, Coolant, Intake,
              Ambient, Transmission, Voltage, Fuel, Flow, Baro, Air, Accel, Peak, Brake, Count };
struct Field { const char *label, *format; unsigned pid; double low, high; };
static const Field fields[Count] = {
    {"Speed","%.0f km/h",13,0,260}, {"Engine speed","%.0f rpm",12,0,8000},
    {"Accelerator","%.0f %%",73,0,100}, {"Throttle","%.0f %%",17,0,100},
    {"Engine load","%.0f %%",4,0,100}, {"Manifold","%.0f kPa",11,0,300},
    {"Oil","%.0f °C",92,-40,170}, {"Coolant","%.0f °C",5,-40,170},
    {"Intake air","%.0f °C",15,-40,170}, {"Outside","%.0f °C",70,-40,85},
    {"Transmission","%.0f °C",0xda12,-48,180}, {"Module voltage","%.1f V",66,0,20},
    {"Fuel level","%.0f %%",47,0,100}, {"Fuel rate","%.1f L/h",94,0,100},
    {"Air pressure","%.0f kPa",51,0,130}, {"Air flow","%.1f g/s",16,0,400},
    {"Longitudinal","%+.2f g",0,-1.5,1.5}, {"Peak acceleration","%.2f g",0,0,1.5},
    {"Peak braking","%.2f g",0,0,1.5}
};
static const Signal pages[4][6] = {
    {Speed,Rpm,Pedal,Throttle,Load,Map}, {Oil,Coolant,Transmission,Intake,Ambient,Count},
    {Accel,Peak,Brake,Speed,Count,Count}, {Fuel,Voltage,Flow,Baro,Air,Speed}
};
static const char *titles[] = {"Sport","Temperatures","G-Force  /  Estimated from speed","Vehicle"};

inline bool decode(Signal id,const unsigned char* data,unsigned n,double& out) {
    if(id>=Accel || id<Speed) return false;
    bool wide=id==Transmission || id==Rpm || id==Voltage || id==Air || id==Flow;
    if(n!=(wide?2u:1u)) return false;
    double raw=wide ? data[0]*256+data[1] : data[0];
    switch(id){
    case Transmission: out=raw-48; break;
    case Intake: case Ambient: case Oil: case Coolant: out=raw-40; break;
    case Rpm: out=raw/4; break;
    case Voltage: out=raw/1000; break;
    case Flow: out=raw/20; break;
    case Air: out=raw/100; break;
    case Fuel: case Pedal: case Throttle: case Load: out=raw*100/255; break;
    default: out=raw;
    }
    if(id==Voltage && (out<5 || out>20)) return false;
    if(id==Rpm && out>12000) return false;
    if(id>=Oil && id<=Transmission && (out<fields[id].low || out>fields[id].high)) return false;
    return true;
}

struct Samples {
    double value[Count], origin;
    Time stamp[Count], since;
    Samples(){ clear(); }
    void clear(){ memset(stamp,0,sizeof stamp); memset(value,0,sizeof value); since=0; origin=0; }
    void set(Signal id,double x,Time now){
        value[id]=x; stamp[id]=now;
        if(id!=Speed) return;
        Time dt=now-since;
        if(since && dt<500) return;
        if(since && dt<=1200){
            double g=(x-origin)*1000/(3.6*9.80665*dt);
            if(fabs(g)<=2){
                set(Accel,g,now);
                if(g>value[Peak]) value[Peak]=g;
                if(-g>value[Brake]) value[Brake]=-g;
                stamp[Peak]=stamp[Brake]=now;
            } else stamp[Accel]=0;
        } else stamp[Accel]=0;
        origin=x; since=now;
    }
    bool fresh(Signal id,Time now,int page) const {
        return id<Count && stamp[id] && (id==Peak || id==Brake ||
            now-stamp[id] < (page==2 ? 1400u : page==0 ? 3000u : 9000u));
    }
};
}
