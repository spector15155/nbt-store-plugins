// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// PluginApp factory and dispatcher bridge follow the NpmManager ABI.
#include "framework.hpp"
#include "link.hpp"
#include "cds_bridge.hpp"
#include <sys/stat.h>
#include <time.h>
#include <dlfcn.h>

namespace {
using namespace vm;
// Use the existing Store log only. A missing log must not prevent startup.
void trace(const char* stage) throw(){
    const char* path="/var/opt/nbtpm/manager.log";
    struct stat s;
    if(lstat(path,&s) || !S_ISREG(s.st_mode) || s.st_uid!=geteuid() ||
       s.st_nlink!=1 || (s.st_mode&07777)!=0600 || s.st_size>1024*1024)return;
    int flags=O_WRONLY|O_APPEND|O_NONBLOCK;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
    int fd=open(path,flags);
    if(fd<0)return;
    struct stat out;
    if(!fstat(fd,&out) && out.st_dev==s.st_dev && out.st_ino==s.st_ino){
        char line[128];
        int n=snprintf(line,sizeof line,"Vehicle Data 0.2.5 pid=%d %s\n",(int)getpid(),stage);
        if(n>0 && n<(int)sizeof line)write(fd,line,n);
    }
    close(fd);
}
bmw::PluginApp* app;
Link linkState;
CdsBridge subscriptions;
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
    subscriptions.stop();
    linkState.reset();
}
void render(Time now,bool force){
    const Samples& data=linkState.display;
    unsigned count=0,expected=0;
    bool unsupported=false;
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
        if(!blank)++expected;
        if(!blank && linkState.unsupported[id])unsupported=true;
        double v;
        if(linkState.cds.reading(data,id,now,page,v)){
            count++;
            const Field& f=fields[id];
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
    int status=count && page==2?75:
        linkState.most.fd>=0?(count?87:88):
        count==expected?2+page:
        linkState.failure==89?89:
        count && (unsupported || linkState.failure || linkState.rejected || linkState.misses)?90:
        count?2+page:
        linkState.gateway.conflict?76:linkState.rejected>=3?77:linkState.misses>=3?78:
        linkState.fd<0 && linkState.next && linkState.failure?int(linkState.failure):74;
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
    bool usedMost=linkState.most.fd>=0;
    if(!linkState.step(page,now)){
        int error=errno;
        unsigned ip=linkState.gateway.target();
        linkState.reset(now+4000);
        char detail[96];
        snprintf(detail,sizeof detail,"stage=%u gateway=%u.%u.%u.%u identified=%d errno=%d",
            linkState.failure,ip>>24,(ip>>16)&255,(ip>>8)&255,ip&255,linkState.gateway.found!=0,error);
        trace(detail);
    }
    if(usedMost!=(linkState.most.fd>=0))trace(usedMost?"MOST reader ended":"starting MOST reader");
    render(now,false);
    schedule();
} catch(...){ stop(); }
bool focus(void*,const bmw::Parcel& p) try {
    bool on=false; p.readBool(on);
    if(!on) stop();
    else if(!visible && app){
        visible=true;
        if(!subscriptions.start(app,linkState.cds,page))trace("CDS unavailable");
        render(nowMs(),true); schedule();
    }
    return true;
} catch(...){ stop(); return false; }
bool change(void* context,const bmw::Parcel&) try {
    if(!app) return false;
    int tab=*static_cast<int*>(context);
    if(tab!=page){
        subscriptions.stop();
        page=tab; linkState.switchPage(page);
        if(visible)subscriptions.start(app,linkState.cds,page);
        render(nowMs(),true);
    }
    schedule();
    return true;
} catch(...){ stop(); return false; }
void noop(void*){}
bool init(bmw::PluginApp* self) try {
    void** table=(void**)dlsym(RTLD_DEFAULT,"_ZTVN3bmw8RunnableE");
    if(!table){trace("dispatcher unavailable");return false;}
    if(!self->onInit()){trace("HMI rejected initialization");return false;}
    memcpy(callbacks,table,sizeof callbacks);
    callbacks[2]=(void*)&noop; callbacks[3]=(void*)&noop; callbacks[4]=(void*)&tick;
    runner.vptr=callbacks+2;
    for(int i=0;i<4;i++){
        bmw::ActionDelegate action={tabs+i,&change};
        self->addHandler(100+i,action);
    }
    bmw::ActionDelegate state={self,&focus};
    self->addHandler(10,1,state);
    trace("initialized");
    return true;
} catch(...){ trace("initialization exception");stop();return false; }
void finalize(bmw::PluginApp* self) try {
    if(app==self){stop();queued=false;app=NULL;}
    self->onFinalize();
} catch(...){ stop(); }
void error(bmw::PluginApp*,unsigned,const bmw::BasicString<char>&){ stop(); }
bmw::PluginApp* create(bmw::IDispatcher& d,const char* name,const bmw::Bundle& p,const bmw::Bundle& c) try {
    if(app){trace("already created");return NULL;}
    trace("creating");
    page=0; queued=false; stop();
    app=new bmw::PluginApp(d,bmw::BasicString<char>(name?name:"NpmVehicleMonitor"),
                           1,0,bmw::RHMI_INTERFACE_VERSION_1,p,c);
    void** base=*reinterpret_cast<void***>(app);
    memcpy(methods,base-2,sizeof methods);
    methods[23]=(void*)&error; methods[24]=(void*)&init; methods[25]=(void*)&finalize;
    *reinterpret_cast<void***>(app)=methods+2;
    return app;
} catch(...){ trace("factory exception");stop();return NULL; }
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
