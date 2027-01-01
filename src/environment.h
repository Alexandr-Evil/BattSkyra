#pragma once
#include "forecast.h"
#include "app_settings.h"
#include <string>
#include <cstdint>
#include <vector>

namespace environment {
void RequestStop();
bool Stopping();
void NetworkJob(bool start);
bool PendingNetworkJobs();
std::wstring LocationKey(const AppSettings& s);
struct Reading {
    int64_t observedEpoch=0,precipEpoch=0;
    std::wstring precipLabel,precipTime;
    bool valid=false, stale=false;
    int value=0, icon=0;
    std::wstring detail, observed, summary, provider;
    std::vector<ForecastHour> forecast;
    std::vector<std::pair<std::wstring,std::wstring>> metrics;
};
struct Snapshot { Reading weather; std::wstring location; int source=-1; };
struct Place {std::wstring name,detail;double latitude=0,longitude=0;};
bool SearchCities(const std::wstring&,const std::wstring& apiKey,int provider,std::vector<Place>&,std::wstring& error);
bool ParseOpenMeteo(const std::string&,Reading&);
bool ParseWeatherAPI(const std::string&,Reading&);
bool ParseWeather(const std::string&,Reading&);
class Client {
    Snapshot data;
    uint64_t weatherDue=0,rateLimit[3]{};
    Snapshot PollWeather(const AppSettings&,bool);
    std::wstring weatherIdentity,location;
public:
    Snapshot Poll(const AppSettings&,bool force=false);
};
}
