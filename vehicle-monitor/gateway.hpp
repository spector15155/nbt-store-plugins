#pragma once
#include <ifaddrs.h>
#include <net/if.h>

namespace vm {
// Only use vehicle interfaces. Addresses below are host byte order.
struct Gateway {
    unsigned local,mask,found,other,otherMask,configured;
    bool conflict;
    Gateway():local(0),mask(0),found(0),other(0),otherMask(0),configured(0),conflict(false){}
    void consider(unsigned ip,unsigned netmask){
        if(!netmask || netmask==0xffffffffu)return;
        bool enet=(ip>>16)==0x0ade;
        if(!enet && (ip>>16)!=0xa9fe)return;
        if(!enet && (local>>16)==0x0ade){
            if(!other || ((ip^0xa9fe1503u)&netmask)==0){other=ip;otherMask=netmask;}
            return;
        }
        if(enet && (local>>16)==0xa9fe){other=local;otherMask=mask;}
        if((local>>16)==(ip>>16)){
            unsigned known=enet?0x0ade7d60u:0xa9fe1503u;
            if(((local^known)&mask)==0 && ((ip^known)&netmask)!=0)return;
        }
        local=ip;mask=netmask;
    }
    static bool usable(unsigned ip,unsigned self,unsigned netmask){
        return self && ip && ip!=self && ((ip^self)&netmask)==0 &&
               (ip>>16)==(self>>16) && ip!=(self|~netmask) && ip!=(self&netmask);
    }
    void selectNetwork(bool alternate,unsigned preferred=0){
        bool useOther=usable(preferred,other,otherMask) ||
            (!usable(preferred,local,mask) && (fallback()==0 || usable(0xa9fe1503u,other,otherMask)));
        if(other && (alternate != useOther)){
            unsigned ip=local,m=mask;local=other;mask=otherMask;other=ip;otherMask=m;
        }
        configured=usable(preferred,local,mask)?preferred:0;
    }
    static unsigned readAddress(const char* path){
        int fd=open(path,O_RDONLY|O_NONBLOCK
#ifdef O_NOFOLLOW
                    |O_NOFOLLOW
#endif
        );
        if(fd<0)return 0;
        char text[32];struct stat info;
        int n=!fstat(fd,&info) && S_ISREG(info.st_mode) && info.st_size>0 &&
              info.st_size<(off_t)sizeof text?read(fd,text,sizeof text):0;
        close(fd);
        if(n<=0 || n!=info.st_size || n>=(int)sizeof text || memchr(text,0,n))return 0;
        while(n && strchr(" \r\n\t",text[n-1]))--n;
        text[n]=0;in_addr address;
        return inet_pton(AF_INET,text,&address)==1?ntohl(address.s_addr):0;
    }
    unsigned savedAddress() const {
        static const char* paths[]={
            "/var/opt/hmi/data/ID5/gateway-ip.txt",
            "/var/opt/hmi/data/ID5/Plugins/ID6LibraryLab/gateway-ip.txt",
            "/var/opt/hmi/data/ID5/Plugins/BoostDeck/gateway-ip.txt",
            "/var/opt/hmi/data/ID5/Plugins/WarmDeck/gateway-ip.txt",
            "/var/opt/hmi/data/ID5/Plugins/ShiftDeck/gateway-ip.txt"
        };
        for(unsigned i=0;i<sizeof paths/sizeof paths[0];++i){
            unsigned ip=readAddress(paths[i]);
            if(usable(ip,local,mask) || usable(ip,other,otherMask))return ip;
        }
        return 0;
    }
    void identifyNetwork(){
        *this=Gateway();
        ifaddrs *list=0;
        if(getifaddrs(&list)!=0)return;
        for(ifaddrs* p=list;p;p=p->ifa_next){
            if(!p->ifa_addr || !p->ifa_netmask || p->ifa_addr->sa_family!=AF_INET ||
               !(p->ifa_flags&IFF_UP))continue;
            consider(ntohl(((sockaddr_in*)p->ifa_addr)->sin_addr.s_addr),
                     ntohl(((sockaddr_in*)p->ifa_netmask)->sin_addr.s_addr));
        }
        freeifaddrs(list);
    }
    unsigned fallback() const {
        if(!local)return 0;
        if(configured)return configured;
        if((local>>16)==0x0ade){
            unsigned ip=0x0ade7d60u; // Observed ENET gateway 10.222.125.96
            return local!=ip && ((ip^local)&mask)==0 ? ip:0;
        }
        return local!=0xa9fe1503u && ((local^0xa9fe1503u)&mask)==0 ? 0xa9fe1503u:0;
    }
    void reply(unsigned ip,const unsigned char* p,unsigned n){
        if(!usable(ip,local,mask) || n<15 || p[0] || p[1] || unsigned(p[2]*256+p[3])!=n-6 ||
           p[4]!=0 || (p[5]!=0x11 && p[5]!=0x12))return;
        for(unsigned i=6;i+9<=n;i++){
            if(memcmp(p+i,"DIAGADR",7)!=0)continue;
            unsigned at=i+7;
            if(p[at]==':' || p[at]=='=')++at;
            while(at<n && (p[at]==' ' || p[at]=='\t'))++at;
            if(at+2>n)continue;
            // Accept both forms seen by the Android ENET client.
            bool gateway=(p[at]=='1' && p[at+1]=='0') ||
                         (p[at]=='0' && (p[at+1]=='A' || p[at+1]=='a'));
            if(!gateway)continue;
            if(at+2<n && p[at+2]>='0' && p[at+2]<='9')continue;
            if(found && found!=ip)conflict=true;
            found=ip;
            break;
        }
    }
    unsigned target() const { return conflict?0:found?found:fallback(); }
};
}
