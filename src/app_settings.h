#pragma once
#include <windows.h>
#include <string>

struct AppSettings {
    std::wstring language=L"system";
    int batteryMinutes=1;
    bool headsetControl=true; // only the verified optional component can run
    int cardTransparency=14; // percent transparent; ~220/255 opacity
    int warningPercent=15; // 0 disables low battery notifications
    static constexpr int WeatherApi=0, Accu=1, OpenMeteo=2;
    int weatherSource=OpenMeteo;
    bool enableWeatherApi=false, enableAccu=false;
    int ActiveSource() const {
        if(weatherSource==WeatherApi && enableWeatherApi && !weatherApiKey.empty())return WeatherApi;
        if(weatherSource==Accu && enableAccu && !accuweatherKey.empty())return Accu;
        return OpenMeteo;
    }
    bool precipitationAlerts=true;
    bool autoUpdates=true,includePreviews=true;
    int weatherMinutes=30;
    bool showBattery=true,showWeather=true;
    bool showDate=false;
    int themeMode=0; // 0 = follow Windows, 1 = light, 2 = dark
    bool autostart=false;
    bool locationFromSystem=false;
    bool lockscreenEnabled=false;
    int lockscreenScale=55;
    COLORREF taskbarColor=CLR_INVALID,lockscreenColor=CLR_INVALID;
    std::wstring city;
    double latitude=0,longitude=0;
    std::wstring weatherApiKey,accuweatherKey;
    std::wstring lockscreenBackground;
};
namespace settings {
AppSettings Load();
void Normalize(AppSettings&);
bool Save(const AppSettings& s,std::wstring& error);
// An immediate colour change must not save unrelated, unfinished form edits.
bool SaveColors(COLORREF selected,std::wstring& error);
bool SaveLanguage(const std::wstring&,std::wstring& error);
bool SaveDate(bool enabled,std::wstring& error);
bool SaveThemeMode(int mode,std::wstring& error);
bool AutostartEnabled();
bool SetAutostart(bool enabled);
bool Validate(const AppSettings& s,std::wstring& error);
std::wstring DataDirectory();
}
