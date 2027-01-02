#pragma once
#include "framework.hpp"
#include "car_data.hpp"
#include <dlfcn.h>

namespace vm {
// Resolve both optional framework methods before installing any callbacks.
// A head unit without CDS still loads the diagnostic monitor.
struct CdsBridge {
    typedef bmw::BasicString<char> Name;
    typedef bmw::BasicString<unsigned short> Body;
    typedef bmw::Delegate<bool,const Body&,void,void,void> Handler;
    typedef void (*Add)(bmw::PluginApp*,Name&,unsigned,const Handler&);
    typedef void (*Remove)(bmw::PluginApp*,Name&);
    struct Subscription {
        CarData* data;
        CarData::Property key;
        const char* name;
    } slots[CarData::Properties];
    bmw::PluginApp* owner;
    Remove remove;
    CdsBridge():owner(NULL),remove(NULL){memset(slots,0,sizeof slots);}
    static bool receive(void* context,const Body& text){
        Subscription& s=*static_cast<Subscription*>(context);
        if(!s.data)return true;
        const unsigned short* p=text.raw();
        char json[512];unsigned n=0;
        while(p && n<sizeof json-1 && p[n]){
            json[n]=p[n]<128?char(p[n]):'?';++n;
        }
        if(p && p[n])n=0;
        while(n && strchr(" \r\n\t",json[n-1]))--n;
        json[n]=0;
        s.data->update(s.key,n && json[n-1]=='}'?json:"");
        return true;
    }
    void stop(){
        for(int i=0;i<CarData::Properties;++i){
            Subscription& s=slots[i];
            if(!s.data)continue;
            s.data=NULL;
            try{
                Name name(s.name);
                remove(owner,name);
            }catch(...){ /* Late notifications find an inactive slot. */ }
        }
        owner=NULL;
    }
    bool start(bmw::PluginApp* app,CarData& data,int page){
        stop();
        Add add=reinterpret_cast<Add>(dlsym(RTLD_DEFAULT,
            "_ZN3bmw9PluginApp33cdsAddPropertyChangedEventHandlerERNS_11BasicStringIcEEjRKNS_8DelegateIbRKNS1_ItEEvvvEE"));
        remove=reinterpret_cast<Remove>(dlsym(RTLD_DEFAULT,
            "_ZN3bmw9PluginApp36cdsRemovePropertyChangedEventHandlerERNS_11BasicStringIcEE"));
        if(!add || !remove)return false;
        owner=app;
        const char* names[]={"driving.speedActual","engine.RPMSpeed","engine.temperature"};
        for(unsigned i=0;i<CarData::Properties;++i){
            if((i==CarData::Road && page==1) || (i==CarData::Engine && page!=0) ||
               (i==CarData::Temperature && page!=1))continue;
            Subscription& s=slots[i];
            s.key=CarData::Property(i);s.data=&data;s.name=names[i];
            Handler handler={&s,&receive};
            Name name(s.name);
            try{add(owner,name,i==CarData::Temperature?1000:100,handler);}
            catch(...){stop();return false;}
        }
        return true;
    }
};
}
