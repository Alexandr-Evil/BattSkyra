// Exercise the production result/cache and display logic without touching the tray.
#include "../src/main.cpp"
#include <cassert>

static std::vector<WidgetItem> rendered, lockRendered;
static COLORREF renderedColor=CLR_INVALID,lockColor=CLR_INVALID;
static std::vector<popup::Row> menuRows;
namespace widget {
bool Create(HINSTANCE, HWND, UINT, bool) { return false; }
void Destroy() {}
bool Alive() { return false; }
void SetItems(const std::vector<WidgetItem>& items, const std::wstring&) { rendered = items; }
void SetLightTheme(bool) {}
void SetCardTransparency(int){}
void SetColor(COLORREF color) {renderedColor=color;}
PixelImage RenderStrip(const std::vector<WidgetItem>&,int,bool,COLORREF){return {};}
bool Reposition() { return false; }
}
namespace lockscreen {int RestoreForUninstall(){return 0;} void Start(HWND,UINT){} void Update(const AppSettings&s,const std::vector<WidgetItem>& items){lockRendered=items;lockColor=appearance::LockscreenColor(s.taskbarColor);} void Stop(){}}
namespace updater {void Close(){} bool Translate(MSG*){return false;}void Complete(const releases::Result&){}void Show(HWND,const releases::Result&,bool,bool,bool){}bool Skipped(const std::wstring&){return false;}}
namespace hsc {Report Poll(const Claims&,HANDLE,HANDLE){return {};}}
namespace settingsui {void HeadsetStatus(const hsc::Report&){} void ReleaseStatus(const std::wstring&,const std::wstring&){} void SetSystemTheme(bool){} void Show(HINSTANCE,HWND,UINT,const std::vector<WidgetItem>&,const std::wstring&){} void Update(const std::vector<WidgetItem>&,const std::wstring&){} void Close(){} bool Translate(MSG*){return false;}}
namespace popup {void Show(HINSTANCE,HWND,const std::wstring&,const std::vector<Row>& rows){menuRows=rows;}}
std::vector<DeviceStatus> PollAllDevices(DeviceClaims*) { return {}; }
void ShutdownDevices() {}
std::wstring DumpHidCollections() { return {}; }

// These child windows have a private class/name and never target the installed app.
static LRESULT CALLBACK TestProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(h,m,w,l);
}
static void lifecycle(){
    wchar_t exe[32768]{};assert(GetModuleFileNameW(nullptr,exe,32768));
    for(bool timeout:{true,false}){
        std::wstring id=L"BattSkyTest_"+std::to_wstring(GetCurrentProcessId());
        std::wstring cmd=L"\""+std::wstring(exe)+L"\" "+id;
        STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION pi{};
        assert(CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&pi));
        HWND target=nullptr;for(int i=0;i<500&&!target;i++){Sleep(10);target=FindWindowW(L"BatteryTestWindow",id.c_str());}
        DWORD idCheck=0;assert(target&&GetWindowThreadProcessId(target,&idCheck)&&idCheck==pi.dwProcessId);
        assert(CloseAndWait(target,timeout?10:5000)==(timeout?3:0));
        assert(WaitForSingleObject(pi.hProcess,5000)==WAIT_OBJECT_0);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    }
    puts("Installer quit handshake: delayed process exit and timeout passed");
}
int main(int argc,char** argv) {
    if(argc==2){
        std::string arg=argv[1];std::wstring id(arg.begin(),arg.end());
        WNDCLASSW wc{};wc.lpfnWndProc=TestProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BatteryTestWindow";
        assert(RegisterClassW(&wc));assert(CreateWindowW(wc.lpszClassName,id.c_str(),WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr));
        SetTimer(nullptr,0,7000,nullptr);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){if(m.message==WM_TIMER)return 1;DispatchMessageW(&m);}Sleep(350);return 0;
    }
    lifecycle();
    g_config.city=L"Екатеринбург";g_config.latitude=56.85;g_config.longitude=60.61;
    environment::Snapshot event;event.location=environment::LocationKey(g_config);event.source=g_config.ActiveSource();event.weather.valid=true;event.weather.precipEpoch=1800;
    assert(RainDue(event,900));assert(!RainDue(event,1900));
    event.weather.stale=true;assert(!RainDue(event,900));event.weather.stale=false;
    lastRainLocation=event.location;lastRain=1800;assert(!RainDue(event,900));
    lastRainLocation.clear();g_config.city=L"Москва";g_config.latitude=55.75;g_config.longitude=37.62;
    assert(!SameWeather(event)&&!RainDue(event,900));
    g_environment=event;g_useWidget=true;UpdateWidget();assert(!g_environment.weather.valid&&rendered.back().text==L"—");
    auto* late=new environment::Snapshot(event);late->location=environment::LocationKey(g_config);
    WndProc(nullptr,WM_ENV,weatherGeneration+1,reinterpret_cast<LPARAM>(late));assert(!g_environment.weather.valid);
    assert(LowColorThreshold()==15);g_config.warningPercent=30;assert(LowColorThreshold()==30);
    g_config.warningPercent=0;assert(LowColorThreshold()==15);g_config.warningPercent=15;
    puts("Stale city results, generations, warning colors and precipitation checks passed");
    TrayEntry sample;sample.st.connected=true;sample.st.percent=15;
    assert(NeedsWarning(sample,15));sample.lowWarned=true;assert(!NeedsWarning(sample,15));
    sample.st.percent=16;assert(!NeedsWarning(sample,15)&&sample.lowWarned);
    sample.st.percent=25;assert(!NeedsWarning(sample,15)&&!sample.lowWarned);
    sample.st.percent=10;assert(!NeedsWarning(sample,0));sample.st.charging=true;assert(!NeedsWarning(sample,15));
    sample.st.charging=false;sample.st.asleep=true;assert(!NeedsWarning(sample,15));
    sample.st.asleep=false;sample.st.percent=-1;assert(!NeedsWarning(sample,15));
    puts("Low battery threshold, disabled, sleep, unknown, charging and duplicate checks passed");
    g_config.showWeather=false;
    g_useWidget = true; // Capture layout through the stub; no Shell_NotifyIcon calls.
    DeviceStatus mouse;
    mouse.key = L"logi:C548:2"; mouse.name = L"MX Master 3S";
    mouse.kind = DeviceKind::Mouse; mouse.percent = 50; mouse.graceSec = 1800;
    std::vector<DeviceStatus> results{mouse};
    OnResults(results);
    assert(rendered.size() == 1 && rendered[0].percent == 50 && !rendered[0].dim);
    results.clear();
    OnResults(results);
    auto& entry = g_entries.at(mouse.key);
    assert(entry.st.percent == -1 && entry.lastPct == 50 && !entry.st.asleep);
    assert(StatusText(entry) == L"50% (last known)");
    assert(rendered[0].percent == 50 && !rendered[0].dim);
    OnResults(results); // Consecutive misses must not invent sleep either.
    assert(!g_entries.at(mouse.key).st.asleep && !rendered[0].dim);
    mouse.percent = 49; results = {mouse}; OnResults(results);
    assert(rendered[0].percent == 49 && !rendered[0].dim);
    assert(StatusText(g_entries.at(mouse.key)) == L"49%");
    mouse.percent = -1; mouse.asleep = true; results = {mouse}; OnResults(results);
    assert(rendered[0].percent == 49 && rendered[0].dim);
    assert(StatusText(g_entries.at(mouse.key)).find(L"asleep") != std::wstring::npos);
    g_entries.at(mouse.key).lastSeen = GetTickCount64() - 1800001;
    results.clear(); OnResults(results);
    assert(g_entries.empty() && rendered.empty());
    mouse.key = L"unknown"; mouse.asleep = false; results = {mouse}; OnResults(results);
    assert(rendered[0].percent == -1 && rendered[0].dim);
    mouse.levelText = L"USB"; results = {mouse}; OnResults(results);
    assert(rendered[0].text == L"USB" && !rendered[0].dim);
    assert(StatusText(g_entries.at(mouse.key)) == L"USB");
    g_config.showWeather=true;g_environment.weather.valid=true;g_environment.weather.value=-2;g_environment.weather.icon=35;UpdateWidget();assert(rendered.size()==2&&rendered.back().type==WidgetType::Weather&&rendered.back().text==L"-2°C");
    g_environment.weather.valid=false;UpdateWidget();assert(rendered.back().condition==-1&&rendered.back().text==L"—");
    g_config.showWeather=false;UpdateWidget();assert(rendered.size()==1);
    g_wantWidget=true;ShowDeviceMenu();assert(menuRows.front().command==ID_BACK&&menuRows.front().stayOpen);
    auto menuDevice=std::find_if(menuRows.begin(),menuRows.end(),[](const popup::Row&r){return r.command==ID_DEVICE_FIRST;});assert(menuDevice!=menuRows.end()&&menuDevice->checked&&menuDevice->stayOpen);
    g_hidden.insert(mouse.key);ShowDeviceMenu();menuDevice=std::find_if(menuRows.begin(),menuRows.end(),[](const popup::Row&r){return r.command==ID_DEVICE_FIRST;});assert(!menuDevice->checked);g_hidden.clear();
    auto widgetMode=std::find_if(menuRows.begin(),menuRows.end(),[](const popup::Row&r){return r.command==ID_MODE_WIDGET;});assert(widgetMode!=menuRows.end()&&widgetMode->checked&&widgetMode->stayOpen);
    // Colour messages must apply without a battery change or pressing Apply.
    const COLORREF pink=RGB(234,182,204),blue=RGB(20,110,220);
    WndProc(nullptr,settingsui::ColorsChanged,pink,0);auto pinkSignature=IconSignature(50,false,false);assert(renderedColor==pink&&lockColor==pink);
    g_entries.at(mouse.key).iconSig=L"cached-pink";
    WndProc(nullptr,settingsui::ColorsChanged,blue,0);assert(renderedColor==blue&&lockColor==blue);assert(g_entries.at(mouse.key).iconSig.empty());assert(IconSignature(50,false,false)!=pinkSignature);
    g_lightTaskbar=true;WndProc(nullptr,settingsui::ColorsChanged,CLR_INVALID,0);assert(renderedColor==CLR_INVALID&&lockColor==RGB(255,255,255));assert(Foreground().r==60);
    g_lightTaskbar=false;assert(Foreground().r==255&&Foreground().g==255&&Foreground().b==255);
    g_config.taskbarColor=blue;HICON icon=IconFor(50,false,false);ICONINFO iconInfo{};assert(GetIconInfo(icon,&iconInfo));BITMAP bitmap{};GetObjectW(iconInfo.hbmColor,sizeof(bitmap),&bitmap);std::vector<DWORD> pixels((size_t)bitmap.bmWidth*bitmap.bmHeight);BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),bitmap.bmWidth,-bitmap.bmHeight,1,32,BI_RGB};HDC dc=CreateCompatibleDC(nullptr);assert(GetDIBits(dc,iconInfo.hbmColor,0,bitmap.bmHeight,pixels.data(),&info,DIB_RGB_COLORS));int opaque=0;for(DWORD pixel:pixels)if((pixel>>24)>=250){assert(((pixel>>16)&255)==GetRValue(blue)&&((pixel>>8)&255)==GetGValue(blue)&&(pixel&255)==GetBValue(blue));++opaque;}assert(opaque>0);DeleteDC(dc);DeleteObject(iconInfo.hbmMask);DeleteObject(iconInfo.hbmColor);DestroyIcon(icon);
    assert(!AppSettings{}.showDate);SYSTEMTIME fixed{};fixed.wDay=3;fixed.wMonth=2;fixed.wYear=2027;assert(appdate::Format(fixed)==L"03.02.2027");fixed.wDay=29;fixed.wMonth=2;fixed.wYear=2028;assert(appdate::Format(fixed)==L"29.02.2028");
    for(bool enabled:{true,false,true,false}){
        WndProc(nullptr,settingsui::DateChanged,enabled,0);
        assert(g_config.showDate==enabled);
        for(const auto& item:rendered)assert(item.type!=WidgetType::Date);
        assert(lockRendered.size()==rendered.size()+(enabled?1:0));
        if(enabled){
            assert(lockRendered.back().type==WidgetType::Date&&lockRendered.back().text==appdate::Current());
            g_lastDate=L"old-date";WndProc(nullptr,WM_TIMECHANGE,0,0);assert(g_lastDate==appdate::Current());
        }
    }
    // A single WLMouse identity updates in place on receiver -> cable -> receiver.
    g_entries.clear();
    mouse = {};
    mouse.key = L"wlmouse:A882"; mouse.name = L"WLMouse Beast X";
    mouse.kind = DeviceKind::Mouse; mouse.percent = 93; mouse.graceSec = 1800;
    mouse.via = L"2.4 GHz receiver"; results = {mouse}; OnResults(results);
    const auto receiverUid = g_entries.at(mouse.key).uid;
    mouse.percent = 87; mouse.charging = true; mouse.via = L"USB cable";
    results = {mouse}; OnResults(results);
    assert(g_entries.size() == 1 && rendered.size() == 1 && rendered[0].percent == 87);
    assert(g_entries.at(mouse.key).uid == receiverUid);
    i18n::Configure(L"en");UpdateWidget();
    assert(rendered[0].subtitle==L"87%, charging");
    mouse.percent=95;results={mouse};
    i18n::Configure(L"ru");OnResults(results);
    assert(rendered[0].subtitle==L"95%, заряжается");
    i18n::Configure(L"system");UpdateWidget();
    if(i18n::Code()==L"ru")assert(rendered[0].subtitle==L"95%, заряжается");
    printf("Charging card RU/EN passed; system locale: %ls\n",i18n::Code().c_str());
    i18n::Configure(L"en");
    mouse.percent = 88; mouse.charging = false; mouse.via = L"2.4 GHz receiver";
    results = {mouse}; OnResults(results);
    assert(g_entries.size() == 1 && rendered.size() == 1 && rendered[0].percent == 88);
    assert(g_entries.at(mouse.key).uid == receiverUid);
    assert(StatusText(g_entries.at(mouse.key)) == L"88%");
    DeviceStatus extra;extra.key=L"hsc:1234:AB01";extra.kind=DeviceKind::Headset;extra.percent=42;
    std::vector<DeviceStatus> separate{extra};OnResults(separate,true);
    assert(g_entries.size()==2);OnResults(results);assert(g_entries.size()==2);
    separate.clear();OnResults(separate,true);assert(g_entries.size()==1&&g_entries.count(mouse.key));
    puts("Separate helper results do not displace native devices");
    g_entries.clear();g_config.showBattery=false;g_config.showWeather=false;
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=WndProc;wc.lpszClassName=L"RCQuitWindow";
    assert(RegisterClassW(&wc));g_stopEvt=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    g_hwnd=CreateWindowW(wc.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    assert(g_hwnd&&g_stopEvt);
    environment::NetworkJob(true);SendMessageW(g_hwnd,WM_CLOSE,0,0);
    assert(closing&&environment::Stopping()&&WaitForSingleObject(g_stopEvt,0)==WAIT_OBJECT_0);
    SendMessageW(g_hwnd,WM_TIMER,TIMER_DRAIN,0);assert(IsWindow(g_hwnd));
    environment::NetworkJob(false);
    for(int n=0;n<100&&IsWindow(g_hwnd);n++){Sleep(10);SendMessageW(g_hwnd,WM_TIMER,TIMER_DRAIN,0);}
    assert(!IsWindow(g_hwnd));CloseHandle(g_stopEvt);puts("Nonblocking shutdown with pending network worker passed");
    puts("Display state passed: cached level stays normal, explicit sleep dims, refresh recovers, expired entries disappear.");
}
