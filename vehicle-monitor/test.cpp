#include "link.hpp"
#include <assert.h>
#include <sys/socket.h>
using namespace vm;

int main(){
    Gateway hex;
    hex.consider(0xa9fec777u,0xffff0000u);
    unsigned char frame[]={0,0,0,10,0,0x11,'D','I','A','G','A','D','R',':','0','a'};
    hex.reply(0xa9fe2001u,frame,sizeof frame);
    assert(hex.found==0xa9fe2001u && hex.target()!=hex.fallback());
    frame[15]='A';hex.reply(0xa9fe2001u,frame,sizeof frame);
    frame[15]='B';hex.reply(0xa9fe2002u,frame,sizeof frame);
    assert(!hex.conflict);
    // Exercise a non-blocking TCP connection, request and display via loopback.
    int server=socket(AF_INET,SOCK_STREAM,0);assert(server>=0);
    sockaddr_in local;memset(&local,0,sizeof local);local.sin_family=AF_INET;
    local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);local.sin_port=htons(6801);
    int reuse=1;setsockopt(server,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof reuse);
    assert(!bind(server,(sockaddr*)&local,sizeof local) && !listen(server,1));
    Link tcp;tcp.gateway.local=INADDR_LOOPBACK;tcp.gateway.found=INADDR_LOOPBACK;
    assert(tcp.openSocket(100));
    int peer=accept(server,0,0);assert(peer>=0);
    assert(tcp.step(2,150));
    unsigned char request[16];assert(read(peer,request,sizeof request)==10 && request[9]==13);
    const unsigned char speed[]={0,0,0,5,0,1,0x12,0xf4,0x41,13,44};
    assert(write(peer,speed,sizeof speed)==sizeof speed && tcp.step(2,200));
    assert(tcp.display.value[Speed]==44);
    close(peer);close(server);tcp.reset();
    Gateway g;
    assert(!g.target());
    Gateway dual;
    dual.consider(0x0ade0101u,0xffffff00u);
    dual.consider(0xa9fec777u,0xffff0000u);
    dual.selectNetwork(false);
    assert(dual.local==0xa9fec777u && dual.target()==0xa9fe1503u);
    Gateway dual2;
    dual2.consider(0xa9fec777u,0xffff0000u);
    dual2.consider(0x0ade7da4u,0xffffff00u);
    dual2.selectNetwork(true);
    assert(dual2.local==0xa9fec777u);
    unsigned char separated[]={0,0,0,11,0,0x12,'D','I','A','G','A','D','R',':',' ','1','0'};
    dual2.reply(0xa9fe1511u,separated,sizeof separated);
    assert(dual2.target()==0xa9fe1511u);
    separated[13]='=';separated[14]='\t';
    dual2.reply(0xa9fe1512u,separated,sizeof separated);
    assert(dual2.conflict && !dual2.target());
    g.consider(0xa9fe0123u,0xffff0000u);
    assert(g.target()==0xa9fe1503u);
    g.consider(0x0ade7da4u,0xffffff00u);
    assert(g.target()==0x0ade7d60u);
    g.consider(0x0ade0101u,0xffffff00u);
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
    l.identified=true;l.reset(100);
    assert(!l.identified && l.next==100);
    l.fd=pair[0]; fcntl(l.fd,F_SETFL,O_NONBLOCK);
    assert(l.step(0,1000));
    unsigned char packet[16];
    assert(read(pair[1],packet,16)==15 && packet[8]==1 && packet[9]==13 && packet[14]==11);
    const unsigned char result[]={0,0,0,2,0,2,0,0,0,0,0,16,0,1,0x12,0xf4,0x41,
        13,82,12,0x32,0xa0,73,125,17,100,4,50,11,128};
    assert(write(pair[1],result,11)==11 && l.step(0,1050));
    assert(l.pending==Speed && !l.display.stamp[Speed]);
    assert(write(pair[1],result+11,sizeof(result)-11)==sizeof(result)-11 && l.step(0,1100));
    assert(l.display.value[Speed]==82 && l.display.value[Rpm]==3240 && l.pending==Count);
    for(int k=0;k<6;k++)assert(l.display.stamp[pages[0][k]]==1100);
    assert(l.step(0,1249) && l.pending==Count);
    assert(l.step(0,1250) && l.pending==Speed);
    assert(read(pair[1],packet,16)==15);
    const unsigned char reject[]={0x12,0xf4,0x7f,1,0x31};
    l.consume(reject,5,1260);
    assert(l.single && !l.unsupported[Speed]);
    assert(l.step(0,1400) && read(pair[1],packet,16)==10);
    const unsigned char slow[]={0x12,0xf4,0x41,13,87};
    l.consume(slow,sizeof slow,1440);
    assert(l.samples.value[Speed]==87 && l.display.value[Speed]==82);
    for(int i=1;i<6;i++){
        assert(l.step(0,1400+i*200) && read(pair[1],packet,16)==10);
        assert(l.display.value[Speed]==82);
        l.consume(reject,sizeof reject,1440+i*200);
    }
    assert(l.display.value[Speed]==87 && l.unsupported[Rpm]);
    l.switchPage(1);
    assert(l.step(1,2700) && read(pair[1],packet,16)==13);
    const unsigned char temps[]={0x12,0xf4,0x41,92,138,5,133,15,75,70,57};
    l.consume(temps,sizeof temps,2750);
    assert(!l.display.stamp[Oil]);
    assert(l.step(1,2850) && read(pair[1],packet,16)==11 && packet[7]==0x18);
    const unsigned char gearbox[]={0x18,0xf4,0x62,0xda,0x12,0,129};
    l.consume(gearbox,sizeof gearbox,2900);
    assert(l.display.value[Transmission]==81 && l.display.value[Oil]==98);
    l.switchPage(0);
    l.local.stamp=3000;l.local.raw=83*64;
    assert(l.step(0,3020) && read(pair[1],packet,16)==14 && packet[9]==12);
    unsigned char oversized[]={0,0,4,1,0,1};
    assert(write(pair[1],oversized,6)==6 && !l.step(0,3050));
    l.reset();
    assert(l.fd==-1 && !l.samples.stamp[Speed] && !l.unsupported[Rpm]);
    assert(read(pair[1],packet,16)==0);
    close(pair[1]);
    l.local.stamp=4000;l.local.raw=77*64;
    assert(l.step(2,4010) && l.fd==-1 && l.display.value[Speed]==77);
    l.reset();
    int high[2];assert(socketpair(AF_UNIX,SOCK_STREAM,0,high)==0);
    l.fd=fcntl(high[0],F_DUPFD,1100);assert(l.fd>=1100);close(high[0]);
    assert(fcntl(l.fd,F_SETFL,O_NONBLOCK)==0);
    l.connecting=true;l.deadline=9000;l.local.attempted=true;
    assert(l.step(0,8000) && !l.connecting);
    l.reset();close(high[1]);
    puts("Group frames, fallback snapshots, local speed, rejection and disconnect passed");
}
