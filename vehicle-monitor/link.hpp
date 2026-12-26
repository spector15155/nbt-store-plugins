#pragma once
#include "telemetry.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "gateway.hpp"

namespace vm {
// One non-blocking socket per visible view. Only the fixed read list below
// can reach the car. One HSFZ identification per view, no ECU writes.
struct Link {
    int fd;
    Gateway gateway;
    bool connecting,identifying,identified;
    unsigned misses,rejected;
    unsigned cursor, used;
    unsigned char buffer[1030];
    Signal pending;
    Time deadline,next;
    Samples samples;
    Link():fd(-1),connecting(false),identifying(false),identified(false),misses(0),rejected(0),cursor(0),used(0),pending(Count),deadline(0),next(0){}
    void reset(Time retry=0){
        if(fd>=0) close(fd);
        fd=-1; connecting=false; identifying=false; pending=Count; cursor=used=0;
        if(!retry){identified=false;misses=rejected=0;gateway=Gateway();}
        next=retry; samples.clear();
    }
    bool beginIdentification(Time now){
        identified=true;
        gateway.identifyNetwork();
        if(!gateway.local)return openSocket(now);
        fd=socket(AF_INET,SOCK_DGRAM,0);
        int on=1;
        sockaddr_in a; memset(&a,0,sizeof a); a.sin_family=AF_INET;
        a.sin_addr.s_addr=htonl(gateway.local);
        const unsigned char query[]={0,0,0,0,0,0x11};
        if(fd>=0 && fcntl(fd,F_SETFL,O_NONBLOCK)==0 &&
           setsockopt(fd,SOL_SOCKET,SO_BROADCAST,&on,sizeof on)==0 &&
           bind(fd,(sockaddr*)&a,sizeof a)==0){
            a.sin_addr.s_addr=htonl(gateway.local|~gateway.mask);a.sin_port=htons(6811);
            if(sendto(fd,query,sizeof query,0,(sockaddr*)&a,sizeof a)==sizeof query){
                identifying=true;deadline=now+600;return true;
            }
        }
        if(fd>=0)close(fd);
        fd=-1;return openSocket(now);
    }
    bool identify(Time now){
        for(int i=0;i<4;i++){
            sockaddr_in source;memset(&source,0,sizeof source);
            socklen_t len=sizeof source;
            int n=recvfrom(fd,buffer,sizeof buffer,0,(sockaddr*)&source,&len);
            if(n<=0)break;
            if(source.sin_family==AF_INET)gateway.reply(ntohl(source.sin_addr.s_addr),buffer,n);
        }
        if(now<deadline)return true;
        close(fd);fd=-1;identifying=false;
        return openSocket(now);
    }
    bool openSocket(Time now){
        if(!gateway.target())return false;
        fd=socket(AF_INET,SOCK_STREAM,0);
        if(fd<0 || fd>=FD_SETSIZE || fcntl(fd,F_SETFL,O_NONBLOCK)<0) return false;
        sockaddr_in a; memset(&a,0,sizeof a); a.sin_family=AF_INET;
        a.sin_port=htons(6801); a.sin_addr.s_addr=htonl(gateway.target());
        connecting=connect(fd,(sockaddr*)&a,sizeof a)!=0;
        deadline=now+1200;
        return !connecting || errno==EINPROGRESS;
    }
    bool sendRead(Signal s){
        unsigned char req[]={0,0,0,4,0,1,0xf4,0x12,1,(unsigned char)fields[s].pid,0};
        int size=10;
        if(s==Transmission){
            req[3]=5; req[7]=0x18; req[8]=0x22; req[9]=0xda; req[10]=0x12;
            size=11;
        }
        return send(fd,req,size,MSG_NOSIGNAL)==size;
    }
    void consume(const unsigned char* p,unsigned n,Time now){
        if(pending==Count || n<4 || p[1]!=0xf4) return;
        bool trans=pending==Transmission;
        if(p[0]!=(trans?0x18:0x12)) return;
        if(p[2]==0x7f && n==5 && p[3]==(trans?0x22:1)){
            if(p[4]!=0x78){ ++rejected; samples.stamp[pending]=0; pending=Count; }
            return;
        }
        if(trans ? (n<5 || p[2]!=0x62 || p[3]!=0xda || p[4]!=0x12)
                 : (p[2]!=0x41 || p[3]!=fields[pending].pid)) return;
        unsigned offset=trans?5:4;
        double v;
        if(decode(pending,p+offset,n-offset,v)){
            misses=rejected=0;
            samples.set(pending,v,now);
        }
        else samples.stamp[pending]=0;
        pending=Count;
    }
    bool receive(Time now){
        int n=recv(fd,buffer+used,sizeof(buffer)-used,0);
        if(n<0) return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR;
        if(!n) return false;
        used+=n;
        while(used>=6){
            unsigned len=buffer[2]*256+buffer[3];
            if(buffer[0] || buffer[1] || len>sizeof(buffer)-6) return false;
            if(used<6+len) break;
            unsigned type=buffer[4]*256+buffer[5];
            if(type==1) consume(buffer+6,len,now);
            if(type==0x12){
                const unsigned char alive[]={0,0,0,2,0,0x13,0,0xf4};
                if(send(fd,alive,sizeof alive,MSG_NOSIGNAL)!=sizeof alive) return false;
            }
            used-=6+len;
            memmove(buffer,buffer+6+len,used);
        }
        return true;
    }
    bool step(int page,Time now){
        if(identifying)return identify(now);
        if(fd<0) return now<next || (identified?openSocket(now):beginIdentification(now));
        if(connecting){
            fd_set out; FD_ZERO(&out); FD_SET(fd,&out); timeval tv={0,0};
            int ready=select(fd+1,0,&out,0,&tv);
            if(!ready) return now<deadline;
            int err=0; socklen_t len=sizeof err;
            if(ready<0 || getsockopt(fd,SOL_SOCKET,SO_ERROR,&err,&len) || err) return false;
            connecting=false;
        }
        if(!receive(now)) return false;
        if(pending!=Count){
            if(now<deadline) return true;
            samples.stamp[pending]=0; pending=Count;
            if(++misses%6==0)return false;
        }
        if(now<next) return true;
        do {pending=pages[page][cursor++%6];} while(pending>=Accel);
        next=now+(page==2?120:page==0?160:550);
        deadline=now+600;
        return sendRead(pending);
    }
};
}
