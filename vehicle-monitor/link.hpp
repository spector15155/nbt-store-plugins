#pragma once
#include "telemetry.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include "gateway.hpp"
#include "local_speed.hpp"
#include "car_data.hpp"
#include "diagnostics.hpp"

namespace vm {
// One non-blocking socket per visible view. Only the fixed read list below
// can reach the car. HSFZ identification on the selected vehicle subnet, no ECU writes.
struct Link {
    int fd;
    Gateway gateway;
    bool connecting,identifying,identified,alternate;
    unsigned failure,stage;
    unsigned misses,rejected;
    unsigned cursor, used;
    LocalSpeed local;
    CarData cds;
    MostReader most;
    DiagnosticLease lease;
    unsigned failures;
    bool dynamicPort;
    Signal reads[6];
    unsigned total,group;
    bool single;
    Time cycle;
    Samples display;
    unsigned char buffer[1030];
    Signal pending;
    Time deadline,next,requestStart;
    bool unsupported[Count];
    static unsigned interval(int page){return page==2?200:page==0?250:1000;}
    Samples samples;
    Link():fd(-1),connecting(false),identifying(false),identified(false),alternate(false),failure(0),stage(0),
        misses(0),rejected(0),cursor(0),used(0),failures(0),dynamicPort(false),total(0),group(0),
        single(false),cycle(0),pending(Count),deadline(0),next(0),requestStart(0){memset(unsupported,0,sizeof unsupported);}
    void reset(Time retry=0){
        if(!retry){
            alternate=false;failure=failures=0;
            most.stop();most.retry=0;cds.clear();
        }else{
            ++failures;
            failure=gateway.conflict?76:!gateway.local?79:!gateway.target()?80:stage?stage:73;
            if(gateway.other)alternate=!alternate;
        }
        if(fd>=0) close(fd);
        lease.release();
        fd=-1; connecting=false; identifying=false; pending=Count; cursor=used=0;
        total=group=0;
        identified=false;
        if(!retry){
            single=false;local.stop();display.clear();memset(unsupported,0,sizeof unsupported);
            misses=rejected=0;gateway=Gateway();samples.clear();
        }else{
            samples.since=0;
            for(int i=Accel;i<Count;i++){
                samples.stamp[i]=display.stamp[i]=0;
                samples.value[i]=display.value[i]=0;
            }
        }
        next=retry;
    }
    void switchPage(int page){
        most.stop();most.retry=0;cds.clear();
        if(page==1)local.stop();
        if(fd>=0 && (!identifying && (pending!=Count || connecting || used))){close(fd);fd=-1;connecting=false;lease.release();}
        pending=Count;cursor=total=group=used=0;single=false;next=0;
        misses=rejected=0;memset(unsupported,0,sizeof unsupported);
        samples.since=0;
        for(int i=Accel;i<Count;i++){samples.stamp[i]=0;samples.value[i]=0;}
        display=samples;
    }
    bool beginIdentification(Time now){
        stage=81;identified=true;
        gateway.identifyNetwork();
        gateway.selectNetwork(alternate,gateway.savedAddress());
        if(!gateway.local)return false;
        dynamicPort=false;
        if(discover(now,7811))return true;
        dynamicPort=true;
        return discover(now,0) || openSocket(now);
    }
    bool discover(Time now,unsigned port){
        fd=socket(AF_INET,SOCK_DGRAM,0);
        int on=1;
        sockaddr_in a; memset(&a,0,sizeof a); a.sin_family=AF_INET;
        // A unicast bind can discard replies addressed to the subnet broadcast.
        a.sin_addr.s_addr=htonl(INADDR_ANY);a.sin_port=htons(port);
        const unsigned char query[]={0,0,0,0,0,0x11};
        if(fd>=0 && fcntl(fd,F_SETFL,O_NONBLOCK)==0 &&
           setsockopt(fd,SOL_SOCKET,SO_BROADCAST,&on,sizeof on)==0 &&
           bind(fd,(sockaddr*)&a,sizeof a)==0){
            a.sin_addr.s_addr=htonl(gateway.local|~gateway.mask);a.sin_port=htons(6811);
            bool sent=sendto(fd,query,sizeof query,0,(sockaddr*)&a,sizeof a)==sizeof query;
            if(gateway.fallback()){
                a.sin_addr.s_addr=htonl(gateway.fallback());
                if(sendto(fd,query,sizeof query,0,(sockaddr*)&a,sizeof a)==sizeof query)sent=true;
            }
            if(sent){identifying=true;deadline=now+750;return true;}
        }
        if(fd>=0)close(fd);
        fd=-1;return false;
    }
    bool identify(Time now){
        for(int i=0;i<4;i++){
            sockaddr_in source;memset(&source,0,sizeof source);
            socklen_t len=sizeof source;
            unsigned char identity[4096];
            int n=recvfrom(fd,identity,sizeof identity,0,(sockaddr*)&source,&len);
            if(n<=0)break;
            if(source.sin_family==AF_INET)gateway.reply(ntohl(source.sin_addr.s_addr),identity,n);
        }
        if(now<deadline)return true;
        close(fd);fd=-1;identifying=false;
        if(!gateway.found && !dynamicPort){
            dynamicPort=true;
            if(discover(now,0))return true;
        }
        return openSocket(now);
    }
    bool openSocket(Time now){
        if(!gateway.target())return false;
        if(!lease.acquire()){failure=89;next=now+500;return true;}
        stage=82;
        fd=socket(AF_INET,SOCK_STREAM,0);
        if(fd<0 || fcntl(fd,F_SETFL,O_NONBLOCK)<0) return false;
        sockaddr_in a; memset(&a,0,sizeof a); a.sin_family=AF_INET;
        a.sin_addr.s_addr=htonl(gateway.local);
        if(bind(fd,(sockaddr*)&a,sizeof a)!=0)return false;
        a.sin_port=htons(6801); a.sin_addr.s_addr=htonl(gateway.target());
        stage=gateway.found?83:84;
        connecting=connect(fd,(sockaddr*)&a,sizeof a)!=0;
        deadline=now+2500;
        return !connecting || errno==EINPROGRESS || errno==EWOULDBLOCK;
    }
    bool sendRead(){
        pending=reads[cursor];
        group=1;
        unsigned char req[15]={0,0,0,4,0,1,0xf4,0x12,1};
        if(pending==Transmission){
            req[3]=5;req[7]=0x18;req[8]=0x22;req[9]=0xda;req[10]=0x12;
        }else{
            if(!single)while(cursor+group<total && reads[cursor+group]!=Transmission)++group;
            req[3]=3+group;
            for(unsigned i=0;i<group;i++)req[9+i]=(unsigned char)fields[reads[cursor+i]].pid;
        }
        int size=6+req[3];
        return send(fd,req,size,MSG_NOSIGNAL)==size;
    }
    void complete(){
        cursor+=group;group=0;pending=Count;
        if(cursor==total)display=samples;
    }
    void split(Time now){
        single=true;group=0;pending=Count;next=now+120;
    }
    void consume(const unsigned char* p,unsigned n,Time now){
        if(pending==Count || n<4 || p[1]!=0xf4)return;
        bool trans=pending==Transmission;
        if(p[0]!=(trans?0x18:0x12))return;
        if(p[2]==0x7f && n==5 && p[3]==(trans?0x22:1)){
            if(p[4]==0x78){
                // Response pending must not overlap the next request.
                deadline=requestStart+5000;
                return;
            }
            if(group>1){split(now);return;}
            if(p[4]==0x11 || p[4]==0x12 || p[4]==0x31)unsupported[pending]=true;
            ++rejected;samples.stamp[pending]=0;complete();return;
        }
        if(trans ? (n<5 || p[2]!=0x62 || p[3]!=0xda || p[4]!=0x12)
                 : (p[2]!=0x41 || p[3]!=fields[pending].pid))return;
        Samples staged=samples;
        unsigned at=trans?5:3;
        for(unsigned i=0;i<group;i++){
            Signal id=reads[cursor+i];
            unsigned size=(id==Transmission || id==Rpm || id==Voltage || id==Air || id==Flow)?2:1;
            if(!trans && i && at<n && p[at]==0x41)++at;
            if((!trans && (at>=n || p[at++]!=fields[id].pid)) || at+size>n){
                if(group>1)split(now);
                return;
            }
            double value;
            if(id!=Speed || !local.fresh(now)){
                if(decode(id,p+at,size,value))staged.set(id,value,now);
                else staged.stamp[id]=0;
            }
            at+=size;
        }
        if(at!=n){if(group>1)split(now);return;}
        samples=staged;misses=rejected=failures=failure=0;complete();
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
        if(page!=1){
            if(!local.attempted)local.start(now);
            local.readLatest(now);
            if(local.fresh(now) && local.stamp!=samples.stamp[Speed]){
                samples.set(Speed,local.raw/64.0,local.stamp);
                // Local speed must remain visible even if every diagnostic read fails.
                display.set(Speed,local.raw/64.0,local.stamp);
                if(page==2 || cursor==total)display=samples;
            }
        }
        if(page==2 && cds.present[Speed] && !local.fresh(now))
            cds.motion.set(Speed,cds.value[Speed],now);
        else cds.motion.clear();
        if(page==2 && (local.fresh(now) || local.waiting(now) || cds.present[Speed])){
            if(fd>=0){close(fd);fd=-1;connecting=identifying=false;}
            lease.release();most.stop();identified=false;
            pending=Count;cursor=total=group=used=0;
            return true;
        }
        if(identifying)return identify(now);
        if(fd<0 && failures>=2 && most.fd<0 && now>=most.retry){
            most.start(page,now);
        }
        if(most.fd>=0){
            if(most.pollPage(page,now,samples,local.fresh(now))){
                display=samples;return true;
            }
            most.stop();identified=false;next=now;
        }
        if(fd<0) return now<next || (identified?openSocket(now):beginIdentification(now));
        if(connecting){
            pollfd out={fd,POLLOUT,0};
            int ready=poll(&out,1,0);
            if(!ready || (ready<0 && errno==EINTR)){
                if(now<deadline)return true;
                errno=ETIMEDOUT;return false;
            }
            if(ready<0)return false;
            int err=0; socklen_t len=sizeof err;
            if(getsockopt(fd,SOL_SOCKET,SO_ERROR,&err,&len))return false;
            if(err){errno=err;return false;}
            if(!(out.revents&POLLOUT) || (out.revents&(POLLERR|POLLHUP|POLLNVAL)))return false;
            connecting=false;
            failure=0;
        }
        stage=85;
        if(!receive(now)) return false;
        if(pending!=Count){
            if(now<deadline) return true;
            if(group>1){split(now);return true;}
            samples.stamp[pending]=0;complete();
            if(++misses%6==0)return false;
        }
        if(lease.requested()){
            close(fd);fd=-1;lease.release();used=0;next=now+500;
            return true;
        }
        if(now<next)return true;
        if(cursor==total){
            if(page!=1 && local.waiting(now))return true;
            cycle=now;cursor=total=0;
            for(unsigned i=0;i<6;i++){
                Signal id=pages[page][i];
                if(id>=Accel || id==Transmission || unsupported[id] || (id==Speed && local.fresh(now)))continue;
                reads[total++]=id;
            }
            if(page==1 && !unsupported[Transmission])reads[total++]=Transmission;
            if(!total){rejected=6;next=now+1000;return true;}
        }
        stage=86;
        if(!sendRead())return false;
        // First pass fills the view promptly. Subsequent grouped reads are
        // paced per page. Single-PID fallback never pipelines requests.
        next=now+(single?200:120);
        if(cursor+group==total && next<cycle+interval(page))next=cycle+interval(page);
        requestStart=now;deadline=now+450;
        return true;
    }
};
}
