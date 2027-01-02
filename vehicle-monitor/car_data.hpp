#pragma once
#include "telemetry.hpp"

namespace vm {
// CDS publishes changed properties on the dispatcher. Values are scoped to
// one visible view, and null/invalid updates withdraw the previous value.
struct CarData {
    enum Property { Road, Engine, Temperature, Properties };
    bool present[Count];
    double value[Count];
    Samples motion;
    CarData(){ clear(); }
    void clear(){memset(present,0,sizeof present);memset(value,0,sizeof value);motion.clear();}
    static bool number(const char* body,const char* key,double low,double high,double& result){
        if(!body || body[0]!='{')return false;
        const char* at=strstr(body,key);
        if(!at)return false;
        at+=strlen(key);
        at+=strspn(at," \r\n\t");
        if(*at++!=':')return false;
        at+=strspn(at," \r\n\t");
        const char* digits=at+(*at=='-');
        size_t whole=strspn(digits,"0123456789");
        if(!whole || whole>5 || (whole>1 && digits[0]=='0'))return false;
        // JSON always uses a dot, including on a Russian-language HU.
        double x=0;
        for(size_t i=0;i<whole;i++)x=x*10+(digits[i]-'0');
        const char* end=digits+whole;
        if(*end=='.'){
            size_t fraction=strspn(++end,"0123456789");
            if(!fraction)return false;
            double scale=1;
            for(size_t i=0;i<fraction;i++){scale*=0.1;x+=(end[i]-'0')*scale;}
            end+=fraction;
        }
        if(*at=='-')x=-x;
        if(x<low || x>high)return false;
        end+=strspn(end," \r\n\t");
        if(*end!='}' && *end!=',')return false;
        result=x;return true;
    }
    void update(Property property,const char* json){
        switch(property){
        case Road:
            present[Speed]=number(json,"\"speedActual\"",0,400,value[Speed]);
            if(!present[Speed])motion.clear();
            break;
        case Engine:present[Rpm]=number(json,"\"RPMSpeed\"",0,12000,value[Rpm]);break;
        case Temperature:
            present[Coolant]=number(json,"\"engine\"",-40,170,value[Coolant]);
            present[Oil]=number(json,"\"oil\"",-40,170,value[Oil]);
            if(present[Coolant] && value[Coolant]>30 && value[Oil]==0)present[Oil]=false;
            break;
        default:break;
        }
    }
    bool reading(const Samples& primary,Signal id,Time now,int page,double& out) const {
        if(id>=Count)return false;
        if(page==2 && !primary.fresh(Speed,now,page) && id>=Accel){
            if(!present[Speed] || !motion.fresh(id,now,page))return false;
            out=motion.value[id];
        }
        else if(primary.fresh(id,now,page))out=primary.value[id];
        else if(present[id])out=value[id];
        else return false;
        return true;
    }
};
}
