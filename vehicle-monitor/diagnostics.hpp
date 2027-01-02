#pragma once
#include "local_speed.hpp"

namespace vm {
struct DiagnosticLease {
    int fd;
    DiagnosticLease():fd(-1){}
    void release(){if(fd>=0)close(fd);fd=-1;}
    bool acquire(){
        if(fd>=0)return true;
        fd=socket(AF_INET,SOCK_DGRAM,0);
        if(fd<0)return false;
        sockaddr_in a;memset(&a,0,sizeof a);a.sin_family=AF_INET;
        a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(42861);
        if(fcntl(fd,F_SETFL,O_NONBLOCK)==0){
            if(!bind(fd,(sockaddr*)&a,sizeof a))return true;
            if(errno==EADDRINUSE)sendto(fd,"?",1,0,(sockaddr*)&a,sizeof a);
        }
        release();return false;
    }
    bool requested(){
        char byte;
        return fd>=0 && recv(fd,&byte,1,0)>0;
    }
};

struct MostReader {
    int fd;
    unsigned used;
    unsigned char bytes[4];
    Time retry,last;
    MostReader():fd(-1),used(0),retry(0),last(0){}
    void stop(){
        if(fd>=0)close(fd);
        fd=-1;used=0;last=0;
    }
    void start(int page,Time now){
        stop();
        fd=readerPipe(page);retry=now+30000;last=now;
    }
    bool pollPage(int page,Time now,Samples& data,bool localSpeed){
        // Consume a bounded number of pipe records on the dispatcher.
        for(int i=0;i<8;i++){
            int n=read(fd,bytes+used,sizeof bytes-used);
            if(n<0 && (errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR))break;
            if(n<=0)return false;
            used+=n;
            if(used<4)continue;
            used=0;
            for(int j=0;j<6;j++){
                Signal id=pages[page][j];
                if(id>=Accel || id==Transmission || fields[id].pid!=bytes[0])continue;
                double x;
                if(decode(id,bytes+2,bytes[1],x)){
                    last=now;
                    if(id!=Speed || !localSpeed)data.set(id,x,now);
                }
                break;
            }
        }
        return now-last<8000;
    }
};
}
