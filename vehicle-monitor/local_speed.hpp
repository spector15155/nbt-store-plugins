#pragma once
#include "telemetry.hpp"
#ifdef __QNX__
#include <spawn.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace vm {
// No DSI threads inside HmiMain3D. A closed pipe ends the child.
inline int readerPipe(int page){
#ifdef __QNX__
        int fd=-1;
        int fds[2];
        if(pipe(fds)<0)return -1;
        int sink=open("/dev/null",O_RDWR);
        if(sink>=0 && fcntl(fds[0],F_SETFL,O_NONBLOCK)==0 && fcntl(fds[0],F_SETFD,FD_CLOEXEC)==0){
            int map[]={sink,sink,sink,fds[1]};
            char tab[]={char('0'+page),0};
            char* args[]={(char*)"/fs/sda1/opt/nbtpm-bt/agent",
                (char*)(page<0?"vehicle-speed":"vehicle-obd"),page<0?0:tab,0};
            char* env[]={(char*)"LD_LIBRARY_PATH=/boot/lib:/lib:/usr/lib:/fs/sda0/opt/sys/lib:/opt/os/lib:/opt/core/lib:/opt/car/lib",(char*)"LC_ALL=C",0};
            struct inheritance attr;memset(&attr,0,sizeof attr);
            attr.flags=SPAWN_NOZOMBIE|SPAWN_SETSIGDEF|SPAWN_SETSIGMASK;
            sigfillset(&attr.sigdefault);sigemptyset(&attr.sigmask);
            if(spawn(args[0],4,map,&attr,args,env)>0)fd=fds[0];
        }
        if(sink>=0)close(sink);
        close(fds[1]);if(fd<0)close(fds[0]);
        return fd;
#else
        (void)page;return -1;
#endif
}
struct LocalSpeed {
    int fd;
    Time started,stamp;
    unsigned raw;
    bool attempted;
    LocalSpeed():fd(-1),started(0),stamp(0),raw(0),attempted(false){}
    void stop(){
        if(fd>=0)close(fd);
        fd=-1; started=stamp=0; attempted=false;
    }
    void start(Time now){
        attempted=true;
        fd=readerPipe(-1);
        if(fd>=0)started=now;
    }
    void readLatest(Time now){
        if(fd<0)return;
        uint16_t values[32];
        int n=read(fd,values,sizeof values);
        if(!n){close(fd);fd=-1;return;}
        if(n>=2 && !(n%2)){
            raw=values[n/2-1];stamp=now;
        }
    }
    bool fresh(Time now) const {return stamp && now-stamp<950;}
    bool waiting(Time now) const {return fd>=0 && !stamp && now-started<650;}
};
}
