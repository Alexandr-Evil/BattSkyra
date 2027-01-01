#include "../src/releases.h"
#include "../src/environment.h"
#include <cassert>
#include <cstdio>
#include <string>
int main(int argc,char**argv){
 using namespace environment;
 if(argc>1&&std::string(argv[1])=="--live-weather"){auto s=settings::Load();s.showWeather=true;Client client;auto r=client.Poll(s);printf("Weather: valid=%d, stale=%d, temperature_C=%d, icon=%d\n",r.weather.valid,r.weather.stale,r.weather.value,r.weather.icon);return r.weather.valid?0:1;}
 AppSettings config;Client test;
 assert(config.city.empty()&&!config.lockscreenEnabled);
 assert(!test.Poll(config).weather.valid);
 AppSettings bad;bad.city=L"Москва";bad.latitude=55.75;bad.longitude=37.62;
 bad.batteryMinutes=0;bad.weatherMinutes=7;bad.lockscreenScale=500;
 settings::Normalize(bad);assert(bad.city==L"Москва"&&bad.latitude==55.75&&bad.longitude==37.62);
 assert(bad.batteryMinutes==1&&bad.weatherMinutes==30&&bad.lockscreenScale==55);
 bad.latitude=91;settings::Normalize(bad);assert(bad.city.empty());
 {AppSettings s;std::wstring error;for(int n:{-1,0,14,70,71}){
    s.cardTransparency=n;assert(settings::Validate(s,error)==(n>=0&&n<=70));
 }}
 assert(config.ActiveSource()==2&&!config.enableWeatherApi&&!config.enableAccu);
 config.weatherApiKey=L"dummy";config.accuweatherKey=L"dummy";
 config.weatherSource=0;assert(config.ActiveSource()==2);config.enableWeatherApi=true;assert(config.ActiveSource()==0);
 config.weatherSource=1;assert(config.ActiveSource()==2);config.enableAccu=true;assert(config.ActiveSource()==1);
 config.enableWeatherApi=config.enableAccu=false;assert(config.ActiveSource()==2);
 assert(config.autoUpdates&&config.includePreviews);
 if(argc>1&&std::string(argv[1])=="--github"){
    auto remote=releases::Check(true);
    printf("GitHub: ok=%d highest=%ls prerelease=%d newer=%d\n",remote.ok,remote.tag.c_str(),remote.preview,releases::Newer(remote.tag));
    return remote.ok?0:1;
 }
 auto fixture=R"([{"tag_name":"v0.10.10","draft":false,"prerelease":true},{"tag_name":"v0.3.4","draft":false,"prerelease":false},{"tag_name":"v0.3.9","draft":false,"prerelease":true},{"tag_name":"v2.0.0","draft":true,"prerelease":false}])";
 auto preview=releases::Select(fixture,true),stable=releases::Select(fixture,false);
 assert(preview.ok&&preview.preview&&preview.tag==L"v0.10.10"&&releases::Newer(preview.tag));
 assert(stable.ok&&!stable.preview&&stable.tag==L"v0.3.4");
 assert(!releases::Newer(releases::version));
 assert(!releases::Select("<html>",true).ok&&!releases::Select("{}",false).ok);
 assert(releases::Select("[]",true).tag.empty());
 assert(releases::Page(preview.tag)==L"https://github.com/Alexandr-Evil/BattSkyra/releases/tag/v0.10.10");
 assert(releases::Page(L"../other")==L"https://github.com/Alexandr-Evil/BattSkyra/releases");
 puts("Official GitHub project, preview/stable filters, version ordering and drafts passed");
 assert(releases::Newer(L"v0.10.0")&&!releases::Newer(L"0.3.0")&&!releases::Newer(L"0.2.9")&&!releases::Newer(L"1.0.0-beta"));
 Reading r;
 assert(ParseOpenMeteo(R"({"utc_offset_seconds":18000,"current":{"temperature_2m":-5,"is_day":1,"weather_code":3,"time":1700000000},"minutely_15":{"time":[1700000900,1700001800],"precipitation":[0,0.2],"weather_code":[3,71]}})",r));
 assert(r.precipEpoch==1700001800&&r.precipLabel==L"Снег"&&r.precipTime==L"03:43");
 puts("Version and snow forecast passed");
 assert(ParseOpenMeteo(R"({"utc_offset_seconds":18000,"current":{"temperature_2m":-17.9,"is_day":1,"weather_code":73,"time":1700000000}})",r));
 assert(r.value==-18&&r.icon==22&&r.stale&&r.observed==L"15.11.2023 03:13");
 assert(!ParseOpenMeteo("{}",r)&&r.value==-18);
 if(argc>1&&std::string(argv[1])=="--open-test"){
    config.weatherApiKey.clear();config.accuweatherKey.clear();
    std::vector<Place> places;std::wstring err;
    if(!SearchCities(L"Екатеринбург",L"",2,places,err)){puts("lookup failed");return 2;}
    const auto& p=places.front();printf("City: %.4f %.4f\n",p.latitude,p.longitude);
    assert(p.name==L"Екатеринбург"&&p.latitude>56&&p.latitude<57&&p.longitude>60&&p.longitude<61);
    config.city=p.name;config.latitude=p.latitude;config.longitude=p.longitude;
    for(int i=0;i<2;i++){
      config.showWeather=true;auto v=test.Poll(config).weather;
      printf("Open-Meteo: valid=%d stale=%d temp=%d icon=%d\n",v.valid,v.stale,v.value,v.icon);
      printf("Forecast: %zu hours\n",v.forecast.size());if(v.forecast.size()!=6)return 4;
      if(!v.valid||v.detail.find(L"Open-Meteo")==std::wstring::npos)return 3;
      config.showWeather=false;assert(!test.Poll(config).weather.valid);
    }
    return 0;
 }
 assert(ParseWeatherAPI(R"({"location":{"name":"Berlin"},"current":{"temp_c":-2.6,"is_day":0,"last_updated":"2026-12-16 12:00","last_updated_epoch":1797422400,"condition":{"text":"Partly cloudy","code":1003}}})",r));
 assert(r.value==-3&&r.icon==35&&r.valid);
 assert(ParseWeatherAPI(R"({"current":{"temp_c":17.4,"is_day":1,"last_updated":"2026-12-16 12:00","last_updated_epoch":1797422400,"condition":{"text":"Sunny","code":1000}}})",r));assert(r.value==17&&r.icon==1);
 assert(ParseWeatherAPI(R"({"current":{"temp_c":5,"is_day":1,"last_updated":"2026-12-16 12:00","last_updated_epoch":1797422400,"condition":{"text":"Thunder","code":1276}}})",r));assert(r.icon==15);
 assert(ParseWeatherAPI(R"({"current":{"temp_c":-3,"is_day":0,"last_updated":"2026-12-16 12:00","last_updated_epoch":1797422400,"condition":{"text":"Snow","code":1213}}})",r));assert(r.icon==43);
 assert(ParseWeatherAPI(R"({"current":{"temp_c":1,"is_day":1,"last_updated":"2026-12-16 12:00","last_updated_epoch":1797422400,"condition":{"text":"Freezing rain","code":1201}}})",r));assert(r.icon==26);
 assert(ParseWeatherAPI(R"({"current":{"temp_c":1,"is_day":1,"last_updated":"2026-12-16 12:00","last_updated_epoch":1797422400,"condition":{"text":"Sleet showers","code":1249}}})",r));assert(r.icon==26);
 auto last=r;assert(!ParseWeatherAPI("<html>Forbidden</html>",r));assert(r.value==last.value);
 assert(!ParseWeatherAPI(R"({"current":{"temp_c":200,"is_day":1,"last_updated_epoch":1,"condition":{"code":1000}}})",r));
 assert(!ParseWeatherAPI(R"({"current":{"temp_c":5,"is_day":1,"last_updated_epoch":1,"condition":{"code":9999}}})",r));
 assert(ParseWeather(R"([{"Temperature":{"Metric":{"Value":-2.6}},"WeatherIcon":12,"WeatherText":"Rain","LocalObservationDateTime":"2026-11-23T16:00:00+05:00","EpochTime":1795431600}])",r));assert(r.value==-3&&r.icon==12);assert(!ParseWeather("[]",r));
 assert(!ParseWeather(R"([{"Temperature":{"Metric":{"Value":200}},"WeatherIcon":12}])",r));
 AppSettings s;std::wstring error;assert(settings::Validate(s,error));s.batteryMinutes=0;assert(!settings::Validate(s,error));s.batteryMinutes=60;s.lockscreenScale=200;assert(settings::Validate(s,error));s.lockscreenScale=201;assert(!settings::Validate(s,error));s.lockscreenScale=50;s.latitude=91;assert(!settings::Validate(s,error));s.latitude=41;s.weatherApiKey=L"has spaces";assert(!settings::Validate(s,error));s.weatherApiKey.clear();s.weatherMinutes=5;assert(settings::Validate(s,error));s.weatherMinutes=10;assert(!settings::Validate(s,error));
 puts("WeatherAPI/AccuWeather response validation and settings limits passed.");
}
