#include "app_settings.h"
#include "i18n.h"
#include <dpapi.h>
#include <shlobj.h>
#include <cmath>
#include <vector>

namespace {
constexpr const wchar_t* key=L"Software\\BattSky";
constexpr const wchar_t* runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* runValue=L"BattSky";
DWORD Number(const wchar_t* n,DWORD fallback){DWORD v=fallback,sz=sizeof(v);RegGetValueW(HKEY_CURRENT_USER,key,n,RRF_RT_REG_DWORD,nullptr,&v,&sz);return v;}
std::wstring Text(const wchar_t* n,const wchar_t* fallback=L""){DWORD sz=0;if(RegGetValueW(HKEY_CURRENT_USER,key,n,RRF_RT_REG_SZ,nullptr,nullptr,&sz)!=ERROR_SUCCESS)return fallback;std::vector<wchar_t>b(sz/2+1,0);if(RegGetValueW(HKEY_CURRENT_USER,key,n,RRF_RT_REG_SZ,nullptr,b.data(),&sz)!=ERROR_SUCCESS)return fallback;return b.data();}
std::wstring Secret(const wchar_t* n){DWORD sz=0;if(RegGetValueW(HKEY_CURRENT_USER,key,n,RRF_RT_REG_BINARY,nullptr,nullptr,&sz)!=ERROR_SUCCESS||sz>65536)return L"";std::vector<BYTE>b(sz);if(RegGetValueW(HKEY_CURRENT_USER,key,n,RRF_RT_REG_BINARY,nullptr,b.data(),&sz)!=ERROR_SUCCESS)return L"";DATA_BLOB in{sz,b.data()},out{};std::wstring value;if(CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)){if(out.cbData%2==0)value.assign((wchar_t*)out.pbData,out.cbData/2);SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);}return value;}
bool PutNumber(const wchar_t*n,DWORD v){return RegSetKeyValueW(HKEY_CURRENT_USER,key,n,REG_DWORD,&v,sizeof(v))==ERROR_SUCCESS;}
bool PutText(const wchar_t*n,const std::wstring&v){return RegSetKeyValueW(HKEY_CURRENT_USER,key,n,REG_SZ,v.c_str(),(DWORD)((v.size()+1)*2))==ERROR_SUCCESS;}
bool Protect(const std::wstring& value,std::vector<BYTE>& bytes){bytes.clear();if(value.empty())return true;DATA_BLOB in{(DWORD)(value.size()*2),(BYTE*)value.data()},out{};if(!CryptProtectData(&in,L"BattSkyra provider key",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return false;bytes.assign(out.pbData,out.pbData+out.cbData);LocalFree(out.pbData);return true;}
}
namespace settings {
bool AutostartEnabled(){wchar_t exe[MAX_PATH]{};GetModuleFileNameW(nullptr,exe,MAX_PATH);wchar_t value[MAX_PATH*2]{};DWORD size=sizeof(value);if(RegGetValueW(HKEY_CURRENT_USER,runKey,runValue,RRF_RT_REG_SZ,nullptr,value,&size)!=ERROR_SUCCESS)return false;std::wstring expected=L"\""+std::wstring(exe)+L"\"";return _wcsicmp(value,expected.c_str())==0;}
bool SetAutostart(bool enabled){HKEY h=nullptr;DWORD disposition=0;if(RegCreateKeyExW(HKEY_CURRENT_USER,runKey,0,nullptr,0,KEY_SET_VALUE,nullptr,&h,&disposition)!=ERROR_SUCCESS)return !enabled;LONG result=ERROR_SUCCESS;if(enabled){wchar_t exe[MAX_PATH]{};GetModuleFileNameW(nullptr,exe,MAX_PATH);std::wstring value=L"\""+std::wstring(exe)+L"\"";result=RegSetValueExW(h,runValue,0,REG_SZ,(const BYTE*)value.c_str(),(DWORD)((value.size()+1)*sizeof(wchar_t)));}else{result=RegDeleteValueW(h,runValue);if(result==ERROR_FILE_NOT_FOUND)result=ERROR_SUCCESS;}RegCloseKey(h);return result==ERROR_SUCCESS;}
std::wstring DataDirectory(){PWSTR path=nullptr;std::wstring p;if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&path))){p=path;CoTaskMemFree(path);}if(p.empty())return L"";p+=L"\\BattSkyra";CreateDirectoryW(p.c_str(),nullptr);return p;}
bool Validate(const AppSettings&s,std::wstring&error){
    if(s.cardTransparency<0||s.cardTransparency>70){error=L"Прозрачность подсказки: от 0 до 70%.";return false;}
    if(s.weatherSource<0||s.weatherSource>2){error=L"Выберите источник погоды.";return false;}
    if(s.themeMode<0||s.themeMode>2){error=L"Выберите цветовую схему окна.";return false;}
    if(s.weatherMinutes!=5&&s.weatherMinutes!=15&&s.weatherMinutes!=30&&s.weatherMinutes!=60){error=L"Интервал погоды должен быть 5, 15, 30 или 60 минут.";return false;}
    if(s.batteryMinutes<1||s.batteryMinutes>60){error=L"Интервал батареи должен быть от 1 до 60 минут.";return false;}
    if(s.lockscreenScale<50||s.lockscreenScale>200){error=L"Размер должен быть от 50 до 200%.";return false;}
    if(s.city.size()>100||!std::isfinite(s.latitude)||!std::isfinite(s.longitude)||s.latitude< -90||s.latitude>90||s.longitude< -180||s.longitude>180){error=L"Выберите город или определите местоположение через Windows.";return false;}
    for(const auto* value:{&s.weatherApiKey,&s.accuweatherKey}){if(value->size()>512||value->find_first_of(L"\r\n\t ")!=std::wstring::npos){error=L"В API-ключе есть пробелы или недопустимые символы.";return false;}}
    return true;
}
void Normalize(AppSettings& s){
    if(s.batteryMinutes<1||s.batteryMinutes>60)s.batteryMinutes=1;
    if(s.weatherMinutes!=5&&s.weatherMinutes!=15&&s.weatherMinutes!=30&&s.weatherMinutes!=60)s.weatherMinutes=30;
    if(s.lockscreenScale<50||s.lockscreenScale>200)s.lockscreenScale=55;
    if(s.city.empty()||s.city.size()>100||!std::isfinite(s.latitude)||!std::isfinite(s.longitude)||
            std::abs(s.latitude)>90||std::abs(s.longitude)>180){
        s.city.clear();s.latitude=s.longitude=0;s.locationFromSystem=false;
    }
    for(auto* k:{&s.weatherApiKey,&s.accuweatherKey})
        if(k->size()>512||k->find_first_of(L"\r\n\t ")!=std::wstring::npos)k->clear();
    s.weatherSource=s.ActiveSource();
}
static double ReadCoordinate(const wchar_t* key){
    auto value=Text(key);wchar_t* end=nullptr;
    auto result=wcstod(value.c_str(),&end);
    return value.empty()||!end||*end?NAN:result;
}
AppSettings Load(){AppSettings s;s.language=Text(L"Language",L"system");if(!i18n::Supported(s.language))s.language=L"system";s.enableWeatherApi=Number(L"EnableWeatherApi",0)==1;
    s.enableAccu=Number(L"EnableAccu",0)==1;
    s.weatherSource=(int)Number(L"WeatherSource",AppSettings::OpenMeteo);s.cardTransparency=(int)Number(L"CardTransparency",14);
    if(s.cardTransparency<0||s.cardTransparency>70)s.cardTransparency=14;
    s.warningPercent=(int)Number(L"WarningPercent",15);
    if(s.warningPercent<0||s.warningPercent>30||s.warningPercent%5)s.warningPercent=15;
    s.batteryMinutes=(int)Number(L"BatteryMinutes",1);s.showDate=Number(L"ShowDate",0)!=0;s.themeMode=(int)Number(L"ThemeMode",0);if(s.themeMode<0||s.themeMode>2)s.themeMode=0;s.autostart=AutostartEnabled();s.locationFromSystem=Number(L"LocationFromSystem",0)!=0;s.showBattery=Number(L"ShowBattery",1)!=0;s.showWeather=Number(L"ShowWeather",1)!=0;s.weatherMinutes=(int)Number(L"WeatherMinutes",30);s.lockscreenEnabled=Number(L"LockscreenEnabled",0)!=0;s.lockscreenScale=(int)Number(L"LockscreenScale",55);s.taskbarColor=Number(L"TaskbarColor",CLR_INVALID);s.lockscreenColor=s.taskbarColor;s.city=Text(L"City");s.latitude=ReadCoordinate(L"Latitude");s.longitude=ReadCoordinate(L"Longitude");s.accuweatherKey=Secret(L"AccuWeatherKeyProtected");s.weatherApiKey=Secret(L"WeatherApiKeyProtected");s.headsetControl=Number(L"HeadsetControl",1)!=0;
    s.autoUpdates=Number(L"AutoUpdates",1)!=0;
    s.includePreviews=Number(L"IncludePreviews",1)!=0;s.precipitationAlerts=Number(L"PrecipitationAlerts",1)!=0;
    s.lockscreenBackground=Text(L"LockscreenBackground");Normalize(s);return s;}
bool SaveLanguage(const std::wstring& language,std::wstring&error){if(!i18n::Supported(language)||!PutText(L"Language",language)){error=L"Не удалось сохранить язык.";return false;}return true;}
bool SaveDate(bool enabled,std::wstring&error){if(!PutNumber(L"ShowDate",enabled?1:0)){error=L"Не удалось сохранить отображение даты.";return false;}return true;}
bool SaveThemeMode(int mode,std::wstring&error){if(mode<0||mode>2||!PutNumber(L"ThemeMode",(DWORD)mode)){error=L"Не удалось сохранить цветовую схему.";return false;}return true;}
bool SaveColors(COLORREF selected,std::wstring&error){if(selected!=CLR_INVALID&&(selected&0xFF000000u)){error=L"Недопустимый цвет.";return false;}if(!PutNumber(L"TaskbarColor",selected)||!PutNumber(L"LockscreenColor",selected)){error=L"Не удалось сохранить цвет.";return false;}return true;}
bool Save(const AppSettings&s,std::wstring&error){if(!Validate(s,error))return false;std::vector<BYTE>a,b;if(!Protect(s.weatherApiKey,a)||!Protect(s.accuweatherKey,b)){error=L"Не удалось защитить API-ключи в Windows.";return false;}bool ok=true;auto n=[&](const wchar_t*k,DWORD v){ok=PutNumber(k,v)&&ok;};auto t=[&](const wchar_t*k,const std::wstring&v){ok=PutText(k,v)&&ok;};t(L"Language",s.language);n(L"HeadsetControl",s.headsetControl);n(L"AutoUpdates",s.autoUpdates);n(L"IncludePreviews",s.includePreviews);n(L"PrecipitationAlerts",s.precipitationAlerts);n(L"EnableWeatherApi",s.enableWeatherApi);n(L"EnableAccu",s.enableAccu);n(L"WeatherSource",s.ActiveSource());n(L"CardTransparency",s.cardTransparency);n(L"WarningPercent",s.warningPercent);n(L"BatteryMinutes",s.batteryMinutes);n(L"ShowDate",s.showDate);n(L"ThemeMode",s.themeMode);if(!SetAutostart(s.autostart)){error=L"Не удалось изменить автозапуск Windows.";return false;}n(L"LocationFromSystem",s.locationFromSystem);n(L"ShowBattery",s.showBattery);n(L"ShowWeather",s.showWeather);n(L"WeatherMinutes",s.weatherMinutes);n(L"LockscreenEnabled",s.lockscreenEnabled);n(L"LockscreenScale",s.lockscreenScale);n(L"TaskbarColor",s.taskbarColor);n(L"LockscreenColor",s.taskbarColor);t(L"City",s.city);t(L"Latitude",std::to_wstring(s.latitude));t(L"Longitude",std::to_wstring(s.longitude));t(L"LockscreenBackground",s.lockscreenBackground);ok=RegSetKeyValueW(HKEY_CURRENT_USER,key,L"WeatherApiKeyProtected",REG_BINARY,a.data(),(DWORD)a.size())==ERROR_SUCCESS&&ok;ok=RegSetKeyValueW(HKEY_CURRENT_USER,key,L"AccuWeatherKeyProtected",REG_BINARY,b.data(),(DWORD)b.size())==ERROR_SUCCESS&&ok;if(!ok)error=L"Не удалось сохранить настройки.";return ok;}
}
