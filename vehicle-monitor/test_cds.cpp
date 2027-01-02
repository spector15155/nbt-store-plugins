// Build with -rdynamic. These stand-ins export the two expected HMI symbols.
#include "cds_bridge.hpp"
#include <cassert>
#include <map>
#include <string>
using namespace vm;
typedef std::map<std::string,CdsBridge::Handler> Handlers;
static Handlers subscriptions;
namespace bmw {
template<class T> BasicString<T>::BasicString(const T* text):data(const_cast<T*>(text)){}
template<class T> BasicString<T>::~BasicString(){}
}
extern "C" void subscribe(bmw::PluginApp*,CdsBridge::Name&,unsigned,const CdsBridge::Handler&)
    asm("_ZN3bmw9PluginApp33cdsAddPropertyChangedEventHandlerERNS_11BasicStringIcEEjRKNS_8DelegateIbRKNS1_ItEEvvvEE");
extern "C" void unsubscribe(bmw::PluginApp*,CdsBridge::Name&)
    asm("_ZN3bmw9PluginApp36cdsRemovePropertyChangedEventHandlerERNS_11BasicStringIcEE");
void subscribe(bmw::PluginApp*,CdsBridge::Name& key,unsigned interval,const CdsBridge::Handler& h){
    assert(interval==100 || interval==1000);
    assert(subscriptions.insert(std::make_pair(std::string(key.raw()),h)).second);
}
void unsubscribe(bmw::PluginApp*,CdsBridge::Name& key){assert(subscriptions.erase(key.raw())==1);}
static void publish(CdsBridge::Handler h,const std::string& value){
    std::basic_string<unsigned short> wide(value.begin(),value.end());
    CdsBridge::Body text(wide.c_str());
    assert(h.stub && h.stub(h.object,text));
}
int main(){
    CdsBridge bridge;CarData data;
    assert(bridge.start(NULL,data,0) && subscriptions.size()==2);
    CdsBridge::Handler rpm=subscriptions["engine.RPMSpeed"];
    publish(rpm,"{\"RPMSpeed\":3050}\n");
    publish(subscriptions["driving.speedActual"],"{\"speedActual\":84.5}");
    assert(data.present[Rpm] && data.value[Rpm]==3050 && data.value[Speed]==84.5);
    data.clear();
    assert(bridge.start(NULL,data,1) && subscriptions.size()==1);
    publish(rpm,"{\"RPMSpeed\":999}");
    assert(!data.present[Rpm]);
    publish(subscriptions["engine.temperature"],"{\"temperature\":{\"engine\":93,\"oil\":102}}");
    assert(data.present[Oil] && data.value[Oil]==102 && data.value[Coolant]==93);
    publish(subscriptions["engine.temperature"],"{\"engine\":98,\"oil\":null}");
    assert(!data.present[Oil] && data.value[Coolant]==98);
    bridge.stop();assert(subscriptions.empty());
    for(int page=2;page<=3;page++){
        assert(bridge.start(NULL,data,page) && subscriptions.size()==1);
        assert(subscriptions.count("driving.speedActual"));
        bridge.stop();assert(subscriptions.empty());
    }
    puts("CDS UTF-16 callbacks, page subscriptions, invalidation and cleanup passed");
}
