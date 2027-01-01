// No USB hardware required. --component uses the pinned executable's synthetic device.
#include "../src/drivers/headsetcontrol.cpp"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
    using namespace hsc;
    std::string hdr=R"({"name":"HeadsetControl","version":"4.4.0","devices":[)";
    std::string one=R"({"id_vendor":"0x1234","id_product":"0xaB01","device":"Headphones","battery":{"status":"BATTERY_CHARGING","level":95}})";
    auto r=Parse(hdr+one+","+one+"]}",{});
    assert(r.state==State::Ready&&r.devices.size()==1&&r.devices[0].percent==95&&r.devices[0].charging);
    assert(r.devices[0].key==L"hsc:1234:AB01"&&r.devices[0].via==L"HeadsetControl");
    r=Parse(hdr+one+"]}",{{0x1234,0xab01}});assert(r.devices.empty()&&r.native==1);
    assert(Parse(hdr+"]}",{}).state==State::Empty);
    assert(Parse("invalid",{}).state==State::Failed);
    assert(Parse(hdr+R"({"id_vendor":"xx","id_product":"13","battery":{"status":"BATTERY_AVAILABLE","level":12}}]})",{}).devices.empty());
    assert(Parse(hdr+R"({"id_vendor":"1234","id_product":"13","battery":{"status":"BATTERY_AVAILABLE","level":101}}]})",{}).devices.empty());
    assert(Parse(hdr+R"({"id_vendor":"1234","id_product":"13","battery":{"status":"BATTERY_UNAVAILABLE","level":0}}]})",{}).devices.empty());
    assert(Run(L"",{},nullptr,nullptr).state==State::Missing);
    puts("HeadsetControl JSON, duplicate suppression, native priority, missing component passed");
    if(argc>1&&std::string(argv[1])=="--component"){
        auto dir=Folder();
        auto report=Run(dir,{},nullptr,nullptr,true);
        assert(report.state==State::Ready&&report.devices.size()==1&&report.devices.front().percent==42);
        auto duplicate=Run(dir,{{0xf00b,0xa00c}},nullptr,nullptr,true);
        assert(duplicate.native==1&&duplicate.devices.empty());
        Handle stop;stop.h=CreateEventW(nullptr,TRUE,TRUE,nullptr);
        assert(Run(dir,{},stop.h,nullptr,true).state==State::Cancelled);
        auto live=Poll({},nullptr,nullptr);
        assert(live.state==State::Empty||live.state==State::Ready);
        printf("HeadsetControl 4.4.0: test 42%%, cancellation passed; live headsets: %zu\n",live.devices.size());
    }
    if(argc>1&&std::string(argv[1])=="--invalid"){
        assert(Poll({},nullptr,nullptr).state==State::Invalid);
        puts("Untrusted executable rejected");
    }
    if(argc>1&&std::string(argv[1])=="--absent"){
        assert(Poll({},nullptr,nullptr).state==State::Missing);
        puts("No helper: native-only mode passed");
    }
}
