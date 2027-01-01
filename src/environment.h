#pragma once
#include "forecast.h"
#include "app_settings.h"
#include <string>
#include <cstdint>
#include <vector>

namespace environment {
struct Reading {
    int64_t precipEpoch=0;
    std::wstring precipLabel,precipTime;
    bool valid=false, stale=false;
    int value=0, icon=0;
    std::wstring detail, observed, summary, provider;
    std::vector<ForecastHour> forecast;
    std::vector<std::pair<std::wstring,std::wstring>> metrics;
};
struct Snapshot { Reading weather; std::wstring repo,release,location; };
struct Place {std::wstring name,detail;double latitude=0,longitude=0;};
bool SearchCities(const std::wstring&,const std::wstring& apiKey,int provider,std::vector<Place>&,std::wstring& error);
bool ParseOpenMeteo(const std::string&,Reading&);
bool ParseWeatherAPI(const std::string&,Reading&);
bool ParseWeather(const std::string&,Reading&);
class Client {
    Snapshot data;
    uint64_t weatherDue=0,releaseDue=0;
    Snapshot PollWeather(const AppSettings&);
    std::wstring weatherIdentity,location;
public:
    Snapshot Poll(const AppSettings&);
};
}
