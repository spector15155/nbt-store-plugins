#include "link.hpp"
#include <assert.h>
#include <sys/socket.h>
using namespace vm;

int main(){
    Gateway g;
    g.consider(0xa9fe0123u,0xffff0000u);
    assert(g.target()==0xa9fe1503u);
    g.consider(0x0ade7da4u,0xffffff00u);
    assert(g.target()==0x0ade7d60u);
    const unsigned char identity[]={0,0,0,9,0,0x11,'D','I','A','G','A','D','R','1','0'};
    g.reply(0x0ade7e61u,identity,sizeof identity);
    g.reply(0x0ade7d61u,identity,sizeof identity-1);
    assert(!g.found);
    g.reply(0x0ade7d61u,identity,sizeof identity);
    assert(g.target()==0x0ade7d61u);
    g.reply(0x0ade7d62u,identity,sizeof identity);
    assert(!g.target() && g.conflict);
    for(int page=0;page<4;page++){
        for(int i=0;i<6;i++){
            Signal id=pages[page][i];
            assert(id==Count || fields[id].high>fields[id].low);
        }
    }
    double v;
    unsigned char rpm[]={0x32,0xa0}, bad[]={0xff,0xff}, oil[]={138}, trans[]={0,129};
    assert(decode(Rpm,rpm,2,v) && v==3240);
    assert(!decode(Rpm,rpm,1,v) && !decode(Rpm,bad,2,v));
    assert(decode(Oil,oil,1,v) && v==98);
    assert(decode(Transmission,trans,2,v) && v==81);
    assert(!decode(Transmission,bad,2,v));
    Samples s;
    s.set(Speed,0,100);
    assert(!s.stamp[Accel]);
    s.set(Speed,18,610);
    assert(s.value[Accel]>.99 && s.value[Accel]<1.01);
    s.set(Speed,9,1120);
    assert(s.value[Brake]>.49 && s.value[Brake]<.51 && s.value[Peak]>.99);
    s.set(Speed,80,4000);
    assert(!s.stamp[Accel] && !s.fresh(Speed,5401,2));
    int pair[2];
    assert(socketpair(AF_UNIX,SOCK_STREAM,0,pair)==0);
    Link l;
    l.fd=pair[0]; fcntl(l.fd,F_SETFL,O_NONBLOCK);
    assert(l.step(0,1000));
    unsigned char packet[16];
    assert(read(pair[1],packet,16)==10 && packet[8]==1 && packet[9]==13);
    const unsigned char result[]={0,0,0,2,0,2,0,0,0,0,0,5,0,1,0x12,0xf4,0x41,13,82};
    assert(write(pair[1],result,11)==11 && l.step(0,1050));
    assert(l.pending==Speed && !l.samples.stamp[Speed]);
    assert(write(pair[1],result+11,sizeof(result)-11)==sizeof(result)-11 && l.step(0,1100));
    assert(l.samples.value[Speed]==82 && l.pending==Count);
    assert(l.step(0,1200) && l.pending==Rpm);
    const unsigned char foreign[]={0x18,0xf4,0x41,12,0,8};
    l.consume(foreign,6,1230);
    assert(l.pending==Rpm);
    const unsigned char reject[]={0x12,0xf4,0x7f,1,0x31};
    l.consume(reject,5,1240);
    assert(l.pending==Count && !l.samples.stamp[Rpm]);
    unsigned char oversized[]={0,0,4,1,0,1};
    assert(write(pair[1],oversized,6)==6 && !l.step(0,1250));
    l.reset();
    assert(l.fd==-1 && !l.samples.stamp[Speed]);
    assert(read(pair[1],packet,16)==10 && read(pair[1],packet,16)==0);
    close(pair[1]);
    puts("Telemetry, framing, rejection, freshness and disconnect passed");
}
