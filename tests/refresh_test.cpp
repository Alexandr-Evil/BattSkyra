#include <windows.h>
#include <cassert>
#include <cstdio>
#include <ctime>
static ULONGLONG tick=100;
#define BATTSKYRA_POLL_TEST
#define GetTickCount64() tick
#include "../src/environment.cpp"
#undef GetTickCount64
namespace {
int calls=0,code=200;
long age=0;
Response Get(const wchar_t*,const std::wstring&){
    ++calls;json j={{"utc_offset_seconds",18000},{"current",{{"temperature_2m",-16.5},{"weather_code",0},{"is_day",1},{"time",std::time(nullptr)-age}}}};
    return {(DWORD)code,j.dump()};
}
}
int main(){
    using namespace environment;
    i18n::Configure(L"ru");AppSettings s;s.weatherMinutes=60;Client c;
    assert(!c.Poll(s).weather.valid&&calls==0);
    s.city=L"Пермь";s.latitude=58;s.longitude=56;
    assert(c.Poll(s).weather.valid&&calls==1);tick+=30000;
    c.Poll(s);assert(calls==1);c.Poll(s,true);assert(calls==2);
    code=503;assert(c.Poll(s,true).weather.stale);tick+=119999;c.Poll(s);assert(calls==3);
    tick++;code=200;assert(!c.Poll(s).weather.stale&&calls==4);
    code=429;c.Poll(s,true);s.showWeather=false;c.Poll(s);s.showWeather=true;
    s.city=L"Москва";s.latitude=55;s.longitude=37;
    assert(!c.Poll(s,true).weather.valid&&calls==5);tick+=3599999;c.Poll(s,true);assert(calls==5);
    tick++;code=200;assert(c.Poll(s).weather.valid&&calls==6);
    age=14401;assert(!c.Poll(s,true).weather.valid);
    for(int n:{56,57,66,67,71,95}){
        json j={{"utc_offset_seconds",0},{"current",{{"time",std::time(nullptr)},{"temperature_2m",0},{"weather_code",3},{"is_day",1}}},
            {"minutely_15",{{"time",{std::time(nullptr)+900}},{"precipitation",{0.2}},{"weather_code",{n}}}}};
        Reading reading;assert(ParseOpenMeteo(j.dump(),reading));
        assert(reading.precipLabel==(n==95?L"Гроза":n==71?L"Снег":L"Ледяные осадки"));
    }
    puts("Manual refresh, cooldown, cache expiration, first run and freezing precipitation passed");
}
