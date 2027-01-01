#include "environment.h"
#include "releases.h"
#include "i18n.h"
#include "../vendor/json.hpp"
#include <winhttp.h>
#include <cmath>
#include <atomic>
namespace environment {
static std::atomic<bool> stopping{false};
static std::atomic<int> jobs{0};
void RequestStop(){stopping=true;}
bool Stopping(){return stopping.load();}
void NetworkJob(bool start){jobs.fetch_add(start?1:-1);}
bool PendingNetworkJobs(){return jobs.load()!=0;}
}
#include <ctime>
#include <sstream>
#include <iomanip>
#include <locale>

namespace {
using nlohmann::json;
std::wstring Wide(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);if(!n)return {};std::wstring v(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),v.data(),n);return v;}
struct Handle {HINTERNET p;~Handle(){if(p)WinHttpCloseHandle(p);}};
struct Response {DWORD status=0;std::string body;};
#ifdef BATTSKYRA_POLL_TEST
Response Get(const wchar_t*,const std::wstring&);
#else
Response Get(const wchar_t* host,const std::wstring& path) {
    if(environment::Stopping())return {};
    const auto deadline=GetTickCount64()+14000;
    Response r;Handle session{WinHttpOpen(L"BattSkyra/0.9.1-RC2",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.p||!WinHttpSetTimeouts(session.p,2500,3000,4000,4000))return r;
    DWORD attempts=1;WinHttpSetOption(session.p,WINHTTP_OPTION_CONNECT_RETRIES,&attempts,sizeof(attempts));
    Handle connection{WinHttpConnect(session.p,host,INTERNET_DEFAULT_HTTPS_PORT,0)};if(!connection.p)return r;
    Handle request{WinHttpOpenRequest(connection.p,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};if(!request.p)return r;
    DWORD redirect=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;WinHttpSetOption(request.p,WINHTTP_OPTION_REDIRECT_POLICY,&redirect,sizeof(redirect));
    const wchar_t* headers=L"Accept: application/json\r\n";
    if(environment::Stopping()||!WinHttpSendRequest(request.p,headers,(DWORD)-1,WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(request.p,nullptr))return r;
    DWORD size=sizeof(r.status);WinHttpQueryHeaders(request.p,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&r.status,&size,nullptr);
    for(;;){if(environment::Stopping()||GetTickCount64()>=deadline)return {};DWORD available=0;if(!WinHttpQueryDataAvailable(request.p,&available)){r.status=0;break;}if(!available)break;if(r.body.size()+available>2*1024*1024){r.status=0;break;}size_t offset=r.body.size();r.body.resize(offset+available);DWORD read=0;if(!WinHttpReadData(request.p,r.body.data()+offset,available,&read)){r.status=0;break;}r.body.resize(offset+read);if(!read)break;}
    return r;
}
#endif
std::wstring Encode(const std::wstring&s){int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,nullptr,nullptr);std::string u(n,0);WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),u.data(),n,nullptr,nullptr);std::wstring out;const wchar_t* hex=L"0123456789ABCDEF";for(unsigned char c:u){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='.'||c=='_'||c=='~')out+=(wchar_t)c;else{out+=L'%';out+=hex[c>>4];out+=hex[c&15];}}return out;}
std::wstring Coordinates(const AppSettings&s){std::wostringstream out;out.imbue(std::locale::classic());out<<std::fixed<<std::setprecision(5)<<s.latitude<<L","<<s.longitude;return out.str();}
bool OldEpoch(int64_t epoch,int hours){return epoch<=0||std::time(nullptr)-epoch>hours*3600;}
void Failed(environment::Reading&r,DWORD status){r.stale=r.valid;r.summary.clear();r.detail=status==401||status==403?L"Проверьте API-ключ и доступный тариф":status==429?L"Лимит запросов — повтор позже":status==200?L"Некорректный ответ сервиса":L"Нет связи с сервисом";}
int WeatherApiIcon(int code,bool day){switch(code){case 1000:return day?1:33;case 1003:return day?3:35;case 1006:case 1009:return 7;case 1030:case 1135:case 1147:return 11;case 1063:case 1150:case 1153:case 1180:case 1183:case 1240:return 12;case 1069:case 1072:case 1168:case 1171:case 1198:case 1201:case 1204:case 1207:case 1237:case 1249:case 1252:case 1261:case 1264:return 26;case 1066:case 1114:case 1117:case 1210:case 1213:case 1216:case 1219:case 1222:case 1225:case 1255:case 1258:return day?22:43;case 1087:case 1273:case 1276:case 1279:case 1282:return 15;case 1186:case 1189:case 1192:case 1195:case 1243:case 1246:return 18;default:return -1;}}
}
namespace releases {
Result Select(const std::string& body,bool previews){
    auto items=json::parse(body,nullptr,false);
    if(!items.is_array())return {};
    Result best;Version highest{};
    best.ok=items.empty();
    for(const auto& item:items){
        if(!item.is_object()||!item.contains("draft")||!item.at("draft").is_boolean())continue;
        if(item.at("draft").get<bool>())continue;
        if(!item.contains("prerelease")||!item.at("prerelease").is_boolean()||
           !item.contains("tag_name")||!item.at("tag_name").is_string())continue;
        bool preview=item.at("prerelease").get<bool>();
        auto tag=Wide(item.at("tag_name").get<std::string>());Version v{};
        if(!Parse(tag,v))continue;
        best.ok=true;
        if(preview&&!previews)continue;
        if(best.tag.empty()||v>highest||(v==highest&&best.preview&&!preview)){
            highest=v;best={};best.ok=true;best.tag=tag;best.preview=preview;
            if(item.contains("body")&&item.at("body").is_string())
                best.notes=Wide(item.at("body").get<std::string>()).substr(0,12000);
            if(!item.contains("assets")||!item.at("assets").is_array())continue;
            for(const auto& a:item.at("assets")){
                if(!a.is_object()||!a.contains("state")||a.at("state")!="uploaded"||
                   !a.contains("name")||!a.at("name").is_string()||
                   !a.contains("size")||!a.at("size").is_number_unsigned()||
                   !a.contains("digest")||!a.at("digest").is_string())continue;
                auto name=Wide(a.at("name").get<std::string>());
                bool zip=name==AssetName(tag,true);
                if(!zip&&name!=AssetName(tag,false))continue;
                auto digest=a.at("digest").get<std::string>();
                auto size=a.at("size").get<uint64_t>();
                if(!size||size>128u*1024*1024||digest.rfind("sha256:",0)!=0)continue;
                Asset file{name,digest.substr(7),(uint32_t)size};
                if(file.valid())(zip?best.zip:best.setup)=file;
            }
        }
    }
    return best;
}
Result Check(bool previews){
    auto response=Get(L"api.github.com",std::wstring(L"/repos/")+repository+L"/releases?per_page=100");
    if(response.status!=200)return {};
    return Select(response.body,previews);
}
}
namespace environment {
static bool Condition(int code,bool day,int& icon,std::wstring& label){
    switch(code){
      case 0: icon=day?1:33; label=L"Ясно";break;
      case 1:case 2:icon=day?3:35;label=L"Переменная облачность";break;
      case 3:icon=7;label=L"Пасмурно";break;
      case 45:case 48:icon=11;label=L"Туман";break;
      case 51:case 53:case 55:icon=18;label=L"Морось";break;
      case 56:case 57:case 66:case 67:icon=26;label=L"Ледяные осадки";break;
      case 61:case 63:case 80:icon=18;label=L"Дождь";break;
      case 65:case 81:case 82:icon=12;label=L"Ливень";break;
      case 71:case 73:case 75:case 77:case 85:case 86:icon=day?22:43;label=L"Снег";break;
      case 95:case 96:case 99:icon=15;label=L"Гроза";break;
      default:return false;
    }
    return true;
}
bool ParseOpenMeteo(const std::string& body,Reading& out){
 try{
    const auto root=json::parse(body);
    const auto& c=root.at("current");
    double temp=c.at("temperature_2m").get<double>();
    auto epoch=c.at("time").get<int64_t>();
    int offset=root.at("utc_offset_seconds").get<int>();
    if(!std::isfinite(temp)||temp< -100||temp>70||epoch<=0||epoch>std::time(nullptr)+3600||std::abs((long long)offset)>50400)return false;
    bool day=c.at("is_day").get<int>()!=0;
    Reading v; std::wstring label;
    if(!Condition(c.at("weather_code").get<int>(),day,v.icon,label))return false;
    // A partial hourly response must not invalidate the current conditions.
    if(root.contains("hourly"))try{
        const auto& h=root.at("hourly");const auto& times=h.at("time");
        for(size_t i=0;i<times.size()&&v.forecast.size()<6;i++){
            auto ts=times.at(i).get<int64_t>();
            if(ts<=epoch)continue;
            if(ts>epoch+21600)break;
            double t=h.at("temperature_2m").at(i).get<double>();
            int icon;std::wstring unused;
            if(!std::isfinite(t)||t< -100||t>70||!Condition(h.at("weather_code").at(i).get<int>(),h.at("is_day").at(i).get<int>()!=0,icon,unused))break;
            std::time_t local=ts+offset;std::tm tm{};wchar_t stamp[8]{};
            if(gmtime_s(&tm,&local)||!std::wcsftime(stamp,8,L"%H:%M",&tm))break;
            v.forecast.push_back({stamp,(int)std::round(t),icon});
        }
    }catch(const json::exception&){v.forecast.clear();}
    if(v.forecast.size()!=6)v.forecast.clear();
    // Only warn about a new event, not precipitation already in progress.
    if(root.contains("minutely_15")&&c.at("weather_code").get<int>()<50)try{
        const auto& m=root.at("minutely_15");const auto& times=m.at("time");
        for(size_t i=0;i<times.size();++i){
            int64_t ts=times.at(i).get<int64_t>();
            if(ts<=epoch)continue;
            if(ts>epoch+3600)break;
            if(m.at("precipitation").at(i).get<double>()<0.1)continue;
            int code=m.at("weather_code").at(i).get<int>();
            std::time_t t=ts+offset;std::tm local{};wchar_t stamp[8]{};
            if(gmtime_s(&local,&t)||!std::wcsftime(stamp,8,L"%H:%M",&local))break;
            int icon=0;std::wstring event;
            if(code<50||!Condition(code,true,icon,event))event=L"Осадки";
            v.precipLabel=i18n::T(event);
            v.precipTime=stamp;v.precipEpoch=ts;break;
        }
    }catch(const json::exception&){}
    label=i18n::T(label);v.summary=label;v.provider=L"Open-Meteo";
    auto add=[&](const char* key,const wchar_t* prefix,const wchar_t* unit,double factor=1.){
        if(c.contains(key)&&c[key].is_number()){
            auto value=std::to_wstring(std::lround(c[key].get<double>()*factor))+i18n::T(unit);
            v.metrics.emplace_back(i18n::T(prefix),value);
            label+=std::wstring(L" · ")+i18n::T(prefix)+L" "+value;
        }
    };
    add("apparent_temperature",L"Ощущается",L"°C");add("wind_speed_10m",L"Ветер",L" м/с");
    add("relative_humidity_2m",L"Влажность",L"%");add("surface_pressure",L"Давление",L" мм рт. ст.",0.750062);
    std::time_t local=epoch+offset;std::tm tm{};wchar_t stamp[32]{};
    if(gmtime_s(&tm,&local)||!std::wcsftime(stamp,32,L"%d.%m.%Y %H:%M",&tm))return false;
    v.observedEpoch=epoch;v.observed=stamp;v.stale=OldEpoch(epoch,4);v.valid=true;v.value=(int)std::round(temp);
    v.detail=label+L" · Open-Meteo";out=std::move(v);return true;
 }catch(...){return false;}
}
bool ParseWeatherAPI(const std::string&body,Reading&out){try{auto j=json::parse(body);auto c=j.at("current");double temp=c.at("temp_c").get<double>();int code=c.at("condition").at("code").get<int>();bool day=c.value("is_day",1)!=0;int icon=WeatherApiIcon(code,day);int64_t epoch=c.at("last_updated_epoch").get<int64_t>();if(!std::isfinite(temp)||temp< -100||temp>70||icon<0||epoch<=0)return false;Reading r;r.valid=true;r.value=(int)std::round(temp);r.icon=icon;r.observed=Wide(c.at("last_updated").get<std::string>());if(epoch<=0||epoch>std::time(nullptr)+3600)return false;r.observedEpoch=epoch;r.stale=OldEpoch(epoch,4);r.summary=Wide(c.at("condition").at("text").get<std::string>());r.provider=L"WeatherAPI.com";r.detail=r.summary+L" · "+r.provider;out=std::move(r);return true;}catch(...){return false;}}
bool ParseWeather(const std::string&body,Reading&out){try{auto j=json::parse(body);auto p=j.at(0);double temp=p.at("Temperature").at("Metric").at("Value").get<double>();int icon=p.at("WeatherIcon").get<int>();auto ts=p.at("LocalObservationDateTime").get<std::string>();if(!std::isfinite(temp)||temp< -100||temp>70||icon<1||icon>44||ts.size()<19)return false;Reading r;r.valid=true;r.value=(int)std::round(temp);r.icon=icon;r.observed=Wide(ts);auto epoch=p.at("EpochTime").get<int64_t>();if(epoch<=0||epoch>std::time(nullptr)+3600)return false;r.observedEpoch=epoch;r.stale=OldEpoch(epoch,4);r.summary=Wide(p.at("WeatherText").get<std::string>());r.provider=L"AccuWeather";r.detail=r.summary+L" · "+r.provider;out=std::move(r);return true;}catch(...){return false;}}
bool SearchCities(const std::wstring& query,const std::wstring&,int,std::vector<Place>& places,std::wstring& error){
 places.clear();error.clear();
 if(query.size()<2||query.size()>100){error=L"Введите название города (от 2 букв).";return false;}
 auto language=i18n::Code();
 for(auto ch:query)if(ch>=0x0400&&ch<=0x04ff){language=L"ru";break;}
 if(language==L"zh-CN")language=L"zh";
 auto path=L"/v1/search?language="+Encode(language)+L"&count=30&name="+Encode(query);
 auto response=Get(L"geocoding-api.open-meteo.com",path);
 if(!response.status)response=Get(L"geocoding-api.open-meteo.com",path);
 if(response.status!=200){error=L"Поиск Open-Meteo недоступен. Повторите позже.";return false;}
 try{
    auto root=json::parse(response.body);
    for(bool ru:{true,false})for(const auto& v:root["results"]){
        if((v.value("country_code","")=="RU")!=ru)continue;
        Place p;p.name=Wide(v.at("name").get<std::string>());
        p.latitude=v.at("latitude").get<double>();p.longitude=v.at("longitude").get<double>();
        if(p.name.empty()||std::abs(p.latitude)>90||std::abs(p.longitude)>180)continue;
        p.detail=Wide(v.value("admin1",""));auto country=Wide(v.value("country",""));
        if(!country.empty()){if(!p.detail.empty())p.detail+=L" · ";p.detail+=country;}
        places.push_back(std::move(p));if(places.size()==6)return true;
    }
 }catch(...){places.clear();error=L"Ошибка ответа Open-Meteo";return false;}
 if(places.empty()){error=L"Город не найден. Уточните название.";return false;}return true;
}
std::wstring LocationKey(const AppSettings& s){return s.city.empty()?L"":Coordinates(s);}
Snapshot Client::Poll(const AppSettings& s,bool force){
    data.location=LocationKey(s);data.source=s.ActiveSource();
    return PollWeather(s,force);
}
Snapshot Client::PollWeather(const AppSettings& s,bool force){
    const int source=data.source;
    const uint64_t now=GetTickCount64();
    const auto& coords=data.location;
    auto identity=std::to_wstring(source)+L"|"+(source==0?s.weatherApiKey:source==1?s.accuweatherKey:L"")+
                  L"|"+coords+L"|"+i18n::Code();
    auto& reading=data.weather;
    if(identity!=weatherIdentity){weatherIdentity=identity;weatherDue=0;location.clear();reading={};}
    if(!s.showWeather||coords.empty()){
        weatherDue=0;reading={};reading.detail=s.showWeather?L"Выберите город":L"отключена";return data;
    }
    if(reading.valid&&OldEpoch(reading.observedEpoch,4)){
        reading={};reading.detail=L"Данные устарели";
    }
    if(now<rateLimit[source]){Failed(reading,429);return data;}
    if(!force&&now<weatherDue)return data;
    weatherDue=now+(uint64_t)s.weatherMinutes*60000;
    auto fail=[&](DWORD status){
        Failed(reading,status);
        if(status==429){rateLimit[source]=GetTickCount64()+3600000;weatherDue=rateLimit[source];}
        else if(status==401||status==403){
            weatherDue=now+3600000;
            if(source==AppSettings::OpenMeteo)reading.detail=L"Доступ к Open-Meteo ограничен";
        }else weatherDue=now+120000;
    };
    if(source==AppSettings::OpenMeteo){
        auto split=coords.find(L',');
        auto path=L"/v1/forecast?latitude="+coords.substr(0,split)+L"&longitude="+coords.substr(split+1)+
          L"&current=temperature_2m,weather_code,is_day,apparent_temperature,wind_speed_10m,relative_humidity_2m,surface_pressure&wind_speed_unit=ms&timezone=auto&timeformat=unixtime&hourly=temperature_2m,weather_code,is_day&forecast_days=2&minutely_15=precipitation,weather_code&forecast_minutely_15=8";
        auto response=Get(L"api.open-meteo.com",path);
        if(response.status!=200||!ParseOpenMeteo(response.body,reading))fail(response.status);
    }else if(source==AppSettings::WeatherApi){
        auto response=Get(L"api.weatherapi.com",L"/v1/current.json?lang="+Encode(i18n::Code())+L"&key="+Encode(s.weatherApiKey)+L"&q="+Encode(coords));
        if(response.status!=200||!ParseWeatherAPI(response.body,reading))fail(response.status);
    }else{
        auto suffix=L"language="+Encode(i18n::Code())+L"&apikey="+Encode(s.accuweatherKey);
        if(location.empty()){
            auto r=Get(L"dataservice.accuweather.com",L"/locations/v1/cities/geoposition/search?q="+Encode(coords)+L"&"+suffix);
            if(r.status==200)try{location=Wide(json::parse(r.body).at("Key").get<std::string>());}catch(const json::exception&){}
            if(location.empty()){fail(r.status);return data;}
        }
        auto r=Get(L"dataservice.accuweather.com",L"/currentconditions/v1/"+Encode(location)+L"?"+suffix);
        if(r.status!=200||!ParseWeather(r.body,reading))fail(r.status);
    }
    if(reading.valid&&OldEpoch(reading.observedEpoch,4)){
        reading={};reading.detail=L"Данные устарели";weatherDue=now+120000;
    }
    return data;
}
}
