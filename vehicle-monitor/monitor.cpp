// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// PluginApp factory and dispatcher bridge follow the NpmManager ABI.
#include "framework.hpp"
#include "link.hpp"
#include <new>
#include <time.h>
#include <dlfcn.h>

namespace {
using namespace vm;
bmw::PluginApp* app;
Link linkState;
void* methods[36];
void* callbacks[5];
struct Runner { void** vptr; } runner;
bool visible, queued;
int page, tabs[]={0,1,2,3};
int lastBar[6];
char lastValue[6][48];
int lastStatus;

Time nowMs(){
    timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return Time(t.tv_sec)*1000+t.tv_nsec/1000000;
}
void stop(){
    visible=false;
    linkState.reset();
}
void render(Time now,bool force){
    const Samples& data=linkState.display;
    unsigned count=0;
    if(force){
        for(int i=0;i<2;i++){
            if(page==2) app->updateModel(90+i,bmw::TextID(70+i));
            else app->updateModel(90+i,bmw::TextID(6));
        }
        app->updateModel(70,bmw::ImageID(57010+page));
        app->updateModel(71,bmw::ImageID(page==2?57351:57002));
    }
    for(int i=0;i<6;i++){
        Signal id=pages[page][i];
        bool blank=id==Count;
        if(force){
            unsigned slot=page*6+i;
            if(blank){
                app->updateModel(30+i,bmw::TextID(6));
                app->updateModel(80+i,bmw::TextID(6));
            } else {
                app->updateModel(30+i,bmw::TextID(10+slot));
                app->updateModel(80+i,bmw::TextID(40+slot));
            }
        }
        char value[48]="--";
        int bar=blank ? 57001 : 57151;
        if(blank) value[0]=0;
        if(data.fresh(id,now,page)){
            count++;
            const Field& f=fields[id];
            double v=data.value[id];
            snprintf(value,sizeof value,f.format,v);
            double fraction=(v-f.low)/(f.high-f.low);
            int level=fraction<0?0:fraction>1?50:int(fraction*50+.5);
            bar=(id==Accel?57200:57100)+level;
        }
        if(force || strcmp(value,lastValue[i])){
            app->updateModel(40+i,value);
            strcpy(lastValue[i],value);
        }
        if(force || bar!=lastBar[i]){
            app->updateModel(50+i,bmw::ImageID(bar));
            if(id==Accel) app->updateModel(71,bmw::ImageID(bar==57151?57351:bar+100));
            lastBar[i]=bar;
        }
    }
    int status=count?(page==2?75:2+page):
        linkState.gateway.conflict?76:linkState.rejected>=3?77:linkState.misses>=3?78:
        linkState.fd<0 && linkState.next?73:74;
    if(force || lastStatus!=status){
        app->updateModel(60,bmw::TextID(status));
        lastStatus=status;
    }
}
void schedule(){
    if(!queued && visible && app){
        app->post(reinterpret_cast<bmw::Runnable*>(&runner),linkState.pending!=Count || linkState.connecting ? 40 : 80);
        queued=true;
    }
}
void tick(void*) try {
    queued=false;
    if(!visible || !app) return;
    Time now=nowMs();
    if(!linkState.step(page,now)) linkState.reset(now+4000);
    render(now,false);
    schedule();
} catch(...){ stop(); }
bool focus(void*,const bmw::Parcel& p) try {
    bool on=false; p.readBool(on);
    if(!on) stop();
    else if(!visible && app){
        visible=true; render(nowMs(),true); schedule();
    }
    return true;
} catch(...){ stop(); return false; }
bool change(void* context,const bmw::Parcel&) try {
    if(!app) return false;
    int tab=*static_cast<int*>(context);
    if(tab!=page){
        page=tab; linkState.switchPage(page); render(nowMs(),true);
    }
    schedule();
    return true;
} catch(...){ stop(); return false; }
void noop(void*){}
bool init(bmw::PluginApp* self) try {
    void** table=(void**)dlsym(RTLD_DEFAULT,"_ZTVN3bmw8RunnableE");
    if(!table || !self->onInit()) return false;
    memcpy(callbacks,table,sizeof callbacks);
    callbacks[2]=(void*)&noop; callbacks[3]=(void*)&noop; callbacks[4]=(void*)&tick;
    runner.vptr=callbacks+2;
    for(int i=0;i<4;i++){
        bmw::ActionDelegate action={tabs+i,&change};
        self->addHandler(100+i,action);
    }
    bmw::ActionDelegate state={self,&focus};
    self->addHandler(10,1,state);
    // The HMI owns the models only after registration. The first focus
    // publishes the complete page and starts the telemetry loop.
    return true;
} catch(...){ stop(); return false; }
void finalize(bmw::PluginApp* self) try {
    if(app==self){stop();queued=false;app=NULL;}
    self->onFinalize();
} catch(...){ stop(); }
void error(bmw::PluginApp*,unsigned,const bmw::BasicString<char>&){ stop(); }
bmw::PluginApp* create(bmw::IDispatcher& d,const char* name,const bmw::Bundle& p,const bmw::Bundle& c) try {
    if(app || !dlsym(RTLD_DEFAULT,"_ZTVN3bmw8RunnableE")) return NULL;
    page=0; queued=false; stop();
    void* memory=::operator new(sizeof(bmw::PluginApp));
    memset(memory,0,sizeof(bmw::PluginApp));
    try{
        app=new(memory) bmw::PluginApp(d,bmw::BasicString<char>(name?name:"NpmVehicleMonitor"),
                                       1,0,bmw::RHMI_INTERFACE_VERSION_1,p,c);
    }catch(...){::operator delete(memory);throw;}
    void** base=*reinterpret_cast<void***>(app);
    memcpy(methods,base-2,sizeof methods);
    methods[23]=(void*)&error; methods[24]=(void*)&init; methods[25]=(void*)&finalize;
    *reinterpret_cast<void***>(app)=methods+2;
    return app;
} catch(...){ stop(); return NULL; }
void destroy(void* object) try {
    if(object==app){stop();app=NULL;queued=false;}
    if(object){
        void** table=*reinterpret_cast<void***>(object);
        reinterpret_cast<void(*)(void*)>(table[1])(object);
    }
} catch(...){ stop(); }
}
extern "C" {
struct Info {
    uint16_t major,minor;
    const char *name,*vendor;
    uint32_t rhmi;
    bmw::PluginApp* (*create)(bmw::IDispatcher&,const char*,const bmw::Bundle&,const bmw::Bundle&);
    void (*destroy)(void*);
};
__attribute__((visibility("default"))) Info pluginAppInfo={1,0,"Vehicle Data","NBT Store",1,&create,&destroy};
}
