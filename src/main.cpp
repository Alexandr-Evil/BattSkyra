#include "updater.h"
#include "releases.h"
#include <ctime>
// Wireless Battery - tray app showing the battery level of wireless mice, headsets and Bluetooth devices.
#include <windows.h>
#include <shellapi.h>
#include <dbt.h>
#include <initguid.h>
#include <hidclass.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "devices.h"
#include "widget.h"
#include "app_settings.h"
#include "environment.h"
#include "settings_ui.h"
#include "i18n.h"
#include "lockscreen.h"
#include <gdiplus.h>
#include <atomic>
#include <memory>
#include "typography.h"
#include "appearance.h"
#include "app_date.h"

namespace {

constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT WM_RESULTS = WM_APP + 2;
constexpr UINT WM_WIDGET_CLICK = WM_APP + 3;
constexpr UINT WM_ENV=WM_APP+4, WM_SETTINGS=WM_APP+5, WM_LOCK=WM_APP+6, WM_OPEN_SETTINGS=WM_APP+7;
constexpr UINT_PTR TIMER_DEBOUNCE = 1;
constexpr UINT_PTR TIMER_WIDGET = 2;
constexpr DWORD POLL_INTERVAL_MS = 60 * 1000;

constexpr UINT PLACEHOLDER_ID = 1;

enum MenuId : UINT { ID_REFRESH = 100, ID_EXIT, ID_MODE_WIDGET, ID_MODE_TRAY, ID_SETTINGS, ID_DEVICES, ID_BACK, ID_DEVICE_FIRST = 1000 };

const wchar_t* kAppName = L"BattSkyra";

const wchar_t* kSettingsKey = L"Software\\BattSky";

HINSTANCE g_inst;
HWND g_hwnd;
HANDLE g_refreshEvt, g_stopEvt, g_worker;
UINT g_taskbarCreatedMsg;
bool g_lightTaskbar;
AppSettings g_config;
int LowColorThreshold(){return g_config.warningPercent>0?g_config.warningPercent:15;}
struct WeatherRequest {AppSettings settings;unsigned generation;};
std::shared_ptr<const WeatherRequest> weatherRequest;
unsigned weatherGeneration=0;
std::atomic<bool> forceWeather{false};
bool SameWeather(const environment::Snapshot& data){
    return data.source==g_config.ActiveSource()&&data.location==environment::LocationKey(g_config);
}
environment::Snapshot g_environment;
std::vector<WidgetItem> g_displayItems;
std::wstring g_lockStatus;
std::atomic<DWORD> g_pollInterval{POLL_INTERVAL_MS};
HANDLE g_environmentWorker=nullptr,g_environmentEvt=nullptr;
HICON g_environmentIcons[2]{};bool g_environmentAdded[2]{};
std::wstring g_lastDate;
std::wstring ProviderStatus(){return L"Погода: "+g_environment.weather.detail+L"\n"+g_lockStatus;}
bool g_wantWidget = true;  // user's choice: taskbar widget (default) or tray icons
bool g_useWidget = false;  // what is actually shown right now

struct TrayEntry {
    UINT uid = 0;
    DeviceStatus st;
    int lastPct = -1;        // last known percentage, kept while the device sleeps
    ULONGLONG lastSeen = 0;
    bool added = false;
    bool lowWarned = false;
    std::wstring iconSig;    // what the current icon shows, to avoid needless redraws
    HICON icon = nullptr;
};
std::map<std::wstring, TrayEntry> g_entries;
std::vector<std::wstring> g_menuDeviceKeys;
bool g_placeholder = false;
HICON g_placeholderIcon = nullptr;

// ---- helpers ----------------------------------------------------------------------------------

UINT StableId(const std::wstring& key) {
    UINT h = 2166136261u;
    for (wchar_t c : key) { h ^= c; h *= 16777619u; }
    return (h & 0x7FFFFFFF) | 0x100;
}

bool ReadLightTaskbar() {
    DWORD v = 0, sz = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS)
        return v != 0;
    return false;
}

bool ReadLightAppsTheme(){DWORD v=1,sz=sizeof(v);if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&v,&sz)==ERROR_SUCCESS)return v!=0;return true;}

// Devices the user chose to hide (by key), stored as a REG_MULTI_SZ.
std::set<std::wstring> g_hidden;

void LoadHidden() {
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kSettingsKey, L"HiddenDevices", RRF_RT_REG_MULTI_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS || !size)
        return;
    std::vector<wchar_t> buf(size / sizeof(wchar_t) + 1, 0);
    if (RegGetValueW(HKEY_CURRENT_USER, kSettingsKey, L"HiddenDevices", RRF_RT_REG_MULTI_SZ, nullptr, buf.data(), &size) != ERROR_SUCCESS)
        return;
    for (const wchar_t* p = buf.data(); *p; p += wcslen(p) + 1) g_hidden.insert(p);
}

void SaveHidden() {
    std::wstring multi;
    for (const auto& k : g_hidden) { multi += k; multi.push_back(L'\0'); }
    multi.push_back(L'\0');
    RegSetKeyValueW(HKEY_CURRENT_USER, kSettingsKey, L"HiddenDevices", REG_MULTI_SZ, multi.data(), (DWORD)(multi.size() * sizeof(wchar_t)));
}

bool IsHidden(const std::wstring& key) { return g_hidden.count(key) != 0; }

bool LoadWidgetMode() {
    DWORD v = 1, sz = sizeof(v);
    RegGetValueW(HKEY_CURRENT_USER, kSettingsKey, L"TaskbarWidget", RRF_RT_REG_DWORD, nullptr, &v, &sz);
    return v != 0;
}

void SaveWidgetMode(bool on) {
    DWORD v = on ? 1 : 0;
    RegSetKeyValueW(HKEY_CURRENT_USER, kSettingsKey, L"TaskbarWidget", REG_DWORD, &v, sizeof(v));
}

// ---- icon rendering ---------------------------------------------------------------------------
// Draws the percentage as large digits with a small level bar underneath. GDI text is rendered
// white-on-black into a scratch bitmap and its brightness is used as the alpha channel, which
// gives smooth edges on the transparent icon.

struct Rgb { BYTE r, g, b; };

HICON RenderIcon(const std::wstring& text, int barPct, Rgb textColor, Rgb barColor, bool dim) {
    HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    UINT dpi = taskbar ? GetDpiForWindow(taskbar) : 0;
    const int S = GetSystemMetricsForDpi(SM_CXSMICON, dpi ? dpi : GetDpiForSystem());
    const int barH = std::max(2, S / 8);
    const int textH = S - barH - 1;

    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    // scratch bitmap for the glyphs
    const int W = S * 3, H = S * 2;
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    void* sbits = nullptr;
    HBITMAP scratch = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &sbits, nullptr, 0);
    HGDIOBJ oldBmp = SelectObject(dc, scratch);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    auto* sp = static_cast<DWORD*>(sbits);

    int bx0 = 0, by0 = 0, bx1 = -1, by1 = -1;
    for (int fh = textH * 2; fh >= 6; fh--) {
        HFONT f = CreateFontW(-fh, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              ANTIALIASED_QUALITY, DEFAULT_PITCH, typography::Family());
        HGDIOBJ oldF = SelectObject(dc, f);
        SetTextCharacterExtra(dc, text.size() >= 3 ? -1 : 0);
        memset(sbits, 0, (size_t)W * H * 4);
        TextOutW(dc, 2, 0, text.c_str(), (int)text.size());
        GdiFlush();
        SelectObject(dc, oldF);
        DeleteObject(f);
        bx0 = W; by0 = H; bx1 = -1; by1 = -1;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (sp[y * W + x] & 0xFF) { bx0 = std::min(bx0, x); bx1 = std::max(bx1, x); by0 = std::min(by0, y); by1 = std::max(by1, y); }
        if (bx1 < 0) break;
        if (bx1 - bx0 + 1 <= S && by1 - by0 + 1 <= textH) break;
    }

    // final icon bitmap
    bi.bmiHeader.biWidth = S;
    bi.bmiHeader.biHeight = -S;
    void* ibits = nullptr;
    HBITMAP color = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &ibits, nullptr, 0);
    auto* ip = static_cast<DWORD*>(ibits);
    memset(ip, 0, (size_t)S * S * 4);
    const int alphaScale = dim ? 140 : 255;
    auto put = [&](int x, int y, Rgb c, int a) {
        if (x < 0 || y < 0 || x >= S || y >= S || a <= 0) return;
        a = a * alphaScale / 255;
        ip[y * S + x] = ((DWORD)a << 24) | ((DWORD)c.r << 16) | ((DWORD)c.g << 8) | c.b;  // straight alpha
    };
    if (bx1 >= 0) {
        int gw = bx1 - bx0 + 1, gh = by1 - by0 + 1;
        int ox = (S - gw) / 2, oy = (textH - gh) / 2;
        for (int y = 0; y < gh; y++)
            for (int x = 0; x < gw; x++)
                put(ox + x, oy + y, textColor, sp[(by0 + y) * W + (bx0 + x)] & 0xFF);
    }
    // level bar: faint track + filled part
    int fill = barPct < 0 ? 0 : std::max(barPct > 0 ? 1 : 0, (barPct * S + 50) / 100);
    for (int y = S - barH; y < S; y++)
        for (int x = 0; x < S; x++) {
            if (x < fill) put(x, y, barColor, 255);
            else put(x, y, g_lightTaskbar ? Rgb{ 0, 0, 0 } : Rgb{ 255, 255, 255 }, 70);
        }

    SelectObject(dc, oldBmp);
    DeleteObject(scratch);
    DeleteDC(dc);

    HBITMAP mask = CreateBitmap(S, S, 1, 1, nullptr);
    {
        HDC mdc = CreateCompatibleDC(nullptr);
        HGDIOBJ o = SelectObject(mdc, mask);
        PatBlt(mdc, 0, 0, S, S, BLACKNESS);
        SelectObject(mdc, o);
        DeleteDC(mdc);
    }
    ICONINFO ii{ TRUE, 0, 0, mask, color };
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(mask);
    DeleteObject(color);
    return icon;
}

Rgb Foreground() {COLORREF color=appearance::TaskbarColor(g_lightTaskbar,g_config.taskbarColor);return {GetRValue(color),GetGValue(color),GetBValue(color)};}
std::wstring IconSignature(int shown,bool charging,bool dim){return std::to_wstring(shown)+(charging?L"c":L"")+(dim?L"d":L"")+(g_lightTaskbar?L"l":L"k")+L":"+std::to_wstring(g_config.taskbarColor);}

HICON IconFor(int pct, bool charging, bool dim) {
    Rgb fg = Foreground();
    Rgb bar = charging        ? Rgb{ 0, 170, 255 }
            : pct <= LowColorThreshold() ? Rgb{ 232, 32, 48 }
            : pct <= 30       ? Rgb{ 255, 150, 0 }
                              : Rgb{ 30, 190, 90 };
    Rgb text = (!charging && pct >= 0 && pct <= LowColorThreshold()) ? Rgb{ 240, 50, 60 } : fg;
    if(g_config.taskbarColor!=CLR_INVALID){text=fg;bar=fg;}
    std::wstring t = pct < 0 ? L"?" : std::to_wstring(pct);
    return RenderIcon(t, pct, text, bar, dim);
}

// ---- tray management --------------------------------------------------------------------------

void CopyTip(wchar_t* dst, size_t cap, const std::wstring& s) {
    wcsncpy(dst, s.c_str(), cap - 1);
    dst[cap - 1] = 0;
}

std::wstring StatusText(const TrayEntry& e) {
    const auto& s = e.st;
    if (!s.connected) return i18n::T(L"off / not connected");
    std::wstring t;
    if (!s.levelText.empty()) t = i18n::T(s.levelText);
    else if (s.percent >= 0) t = std::to_wstring(s.percent) + L"%";
    else if (e.lastPct >= 0) t = std::to_wstring(e.lastPct) + i18n::T(L"% (last known)");
    else t = i18n::T(L"unknown");
    if (!s.detail.empty()) t += L" · " + s.detail;
    if (!s.note.empty()) t += L" · " + s.note;
    if (s.charging) t += i18n::T(L", charging");
    if (s.asleep) t += i18n::T(L", asleep");
    return t;
}

bool TrayCall(DWORD msg, UINT uid, HICON icon, const std::wstring& tip, const wchar_t* infoTitle = nullptr,
              const std::wstring& info = L"") {
    NOTIFYICONDATAW nid{ sizeof(nid) };
    nid.hWnd = g_hwnd;
    nid.uID = uid;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = WM_TRAY;
    nid.hIcon = icon;
    CopyTip(nid.szTip, ARRAYSIZE(nid.szTip), tip);
    if (infoTitle) {
        nid.uFlags |= NIF_INFO;
        CopyTip(nid.szInfoTitle, ARRAYSIZE(nid.szInfoTitle), infoTitle);
        CopyTip(nid.szInfo, ARRAYSIZE(nid.szInfo), info);
        nid.dwInfoFlags = uid==5?NIIF_WARNING:NIIF_INFO;
    }
    if(!Shell_NotifyIconW(msg, &nid))return false;
    if (msg == NIM_ADD) {
        nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &nid);
    }
    return true;
}

void TrayDelete(UINT uid) {
    NOTIFYICONDATAW nid{ sizeof(nid) };
    nid.hWnd = g_hwnd;
    nid.uID = uid;
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

void UpdatePlaceholder() {
    if (g_useWidget) {
        if (g_placeholder) { TrayDelete(PLACEHOLDER_ID); g_placeholder = false; }
        return;
    }
    bool any = g_environmentAdded[0]||g_environmentAdded[1];
    for (auto& [k, e] : g_entries) any |= e.added;
    if (!any && !g_placeholder) {
        if (!g_placeholderIcon) g_placeholderIcon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
        TrayCall(NIM_ADD, PLACEHOLDER_ID, g_placeholderIcon, L"BattSkyra\n"+i18n::T(L"No devices with battery info found"));
        g_placeholder = true;
    } else if (any && g_placeholder) {
        TrayDelete(PLACEHOLDER_ID);
        g_placeholder = false;
    }
}

void ApplyEntry(TrayEntry& e) {
    const auto& s = e.st;
    bool visible = g_config.showBattery && s.connected && !g_useWidget && !IsHidden(s.key);
    if (!visible) {
        if (e.added) { TrayDelete(e.uid); e.added = false; }
        return;
    }
    int shown = s.percent >= 0 ? s.percent : e.lastPct;
    bool dim = s.asleep || shown < 0;
    std::wstring sig = IconSignature(shown,s.charging,dim);
    if (sig != e.iconSig || !e.icon) {
        if (e.icon) DestroyIcon(e.icon);
        e.icon = IconFor(shown, s.charging, dim);
        e.iconSig = sig;
    }
    std::wstring tip = s.name + L"\n" + StatusText(e);

    e.added=TrayCall(e.added ? NIM_MODIFY : NIM_ADD,e.uid,e.icon,tip);
}

int KindOrder(DeviceKind k) {  // headset first, then mouse, ... (matches the left-to-right layout)
    switch (k) {
        case DeviceKind::Headset:  return 0;
        case DeviceKind::Mouse:    return 1;
        case DeviceKind::Keyboard: return 2;
        case DeviceKind::Gamepad:  return 3;
        default:                   return 4;
    }
}

void UpdateWidget() {
    if(g_config.showWeather&&!SameWeather(g_environment)){
        g_environment={};g_environment.source=g_config.ActiveSource();g_environment.location=environment::LocationKey(g_config);
        g_environment.weather.detail=g_config.city.empty()?L"Выберите город":L"Обновляем погоду…";
    }
    const auto today=appdate::Current();
    std::vector<const TrayEntry*> list;
    for (auto& [k, e] : g_entries)
        if (g_config.showBattery && e.st.connected && !IsHidden(k)) list.push_back(&e);
    std::sort(list.begin(), list.end(), [](const TrayEntry* a, const TrayEntry* b) {
        int ka = KindOrder(a->st.kind), kb = KindOrder(b->st.kind);
        return ka != kb ? ka < kb : a->st.name < b->st.name;
    });
    std::vector<WidgetItem> items;
    std::wstring tip;
    for (auto* e : list) {
        WidgetItem it;
        it.kind = e->st.kind;
        it.percent = e->st.percent >= 0 ? e->st.percent : e->lastPct;
        it.text = i18n::T(e->st.levelText);
        it.charging = e->st.charging;
        it.dim = e->st.asleep || (it.percent < 0 && it.text.empty());
        it.low = !it.charging && it.percent >= 0 && it.percent <= LowColorThreshold();
        it.bluetooth = e->st.via == L"Bluetooth";
        it.title=e->st.name;it.subtitle=StatusText(*e);
        items.push_back(it);
        if (!tip.empty()) tip += L"\n";
        tip += e->st.name + L": " + StatusText(*e);
    }
    if (tip.empty()) tip = L"BattSkyra: "+i18n::T(L"No devices with battery info found");
    if(g_config.showWeather){const auto&r=g_environment.weather;WidgetItem item;item.type=WidgetType::Weather;item.condition=r.valid?r.icon:-1;item.text=r.valid?std::to_wstring(r.value)+L"°C":L"—";item.dim=!r.valid||r.stale;
        item.title=g_config.city.empty()?i18n::T(L"Погода"):g_config.city;
        item.subtitle=i18n::Detail(r.summary.empty()?r.detail:r.summary);
        item.source=r.provider;item.observed=r.observed;item.metrics=r.metrics;if(!r.stale)item.forecast=r.forecast;
        if(r.stale&&r.observedEpoch){
            auto minutes=std::max<int64_t>(0,(std::time(nullptr)-r.observedEpoch)/60);
            item.observed=std::to_wstring(minutes)+i18n::T(L" мин назад");
        }
        items.push_back(item);tip+=L"\n"+i18n::Detail(r.detail)+(r.observed.empty()?L"":L"\n"+r.observed)+(r.stale?i18n::T(L" · сохранённое значение"):L"");}
    g_lastDate=today;
    g_displayItems=items;
    if(g_useWidget)widget::SetItems(items, tip);
    settingsui::Update(items,ProviderStatus());
    auto lockItems=items;
    if(g_config.showDate){WidgetItem date;date.type=WidgetType::Date;date.text=today;lockItems.push_back(date);}
    lockscreen::Update(g_config,lockItems);
}

void UpdateEnvironmentTray(){bool visible=!g_useWidget&&g_config.showWeather;UINT uid=2;if(!visible){if(g_environmentAdded[0])TrayDelete(uid);g_environmentAdded[0]=false;return;}const auto&r=g_environment.weather;if(g_environmentIcons[0])DestroyIcon(g_environmentIcons[0]);g_environmentIcons[0]=RenderIcon(r.valid?std::to_wstring(r.value)+L"°":L"?",-1,Foreground(),Foreground(),!r.valid||r.stale);TrayCall(g_environmentAdded[0]?NIM_MODIFY:NIM_ADD,uid,g_environmentIcons[0],i18n::Detail(r.detail)+L"\n"+(r.valid?std::to_wstring(r.value)+L"°C":i18n::T(L"Нет данных"))+L"\n"+r.observed);g_environmentAdded[0]=true;if(g_environmentAdded[1]){TrayDelete(3);g_environmentAdded[1]=false;}}

constexpr UINT warningId=5;
constexpr UINT_PTR warningTimer=12;
bool warningVisible=false;
void ClearWarning(){
    KillTimer(g_hwnd,warningTimer);
    if(warningVisible)TrayDelete(warningId);
    warningVisible=false;
}
bool NeedsWarning(TrayEntry& e,int limit){
    const auto& s=e.st;
    if(s.charging||s.percent>limit+5||!limit)e.lowWarned=false;
    return limit>0&&!e.lowWarned&&s.connected&&!s.asleep&&!s.charging&&s.percent>=0&&s.percent<=limit;
}
struct Notice {
    UINT id;UINT_PTR timer;bool visible=false;
    void Clear(){if(g_hwnd)KillTimer(g_hwnd,timer);if(visible)TrayDelete(id);visible=false;}
    bool Show(const std::wstring& title,const std::wstring& body){
        if(!g_hwnd)return false;
        auto icon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
        visible=TrayCall(visible?NIM_MODIFY:NIM_ADD,id,icon,L"BattSkyra",title.c_str(),body);
        if(visible&&!SetTimer(g_hwnd,timer,45000,nullptr))Clear();
        return visible;
    }
};
Notice rainNotice{6,13},updateNotice{7,14};
std::wstring notifiedVersion,lastRainLocation;
int64_t lastRain=0;
bool RainDue(const environment::Snapshot& data,int64_t now){
    const auto& w=data.weather;
    return SameWeather(data)&&!data.location.empty()&&g_config.showWeather&&g_config.precipitationAlerts&&g_config.ActiveSource()==AppSettings::OpenMeteo&&
        w.valid&&!w.stale&&w.precipEpoch>now&&w.precipEpoch<=now+3600&&
        (lastRainLocation!=data.location||w.precipEpoch>lastRain+3600);
}
void CheckNotices(const environment::Snapshot& data){
    const auto& w=data.weather;
    if(RainDue(data,std::time(nullptr))&&rainNotice.Show(g_config.city+L" · Open-Meteo",w.precipLabel+i18n::T(L" около ")+w.precipTime+i18n::T(L" по местному времени"))){
        lastRainLocation=data.location;lastRain=w.precipEpoch;
    }
}
constexpr UINT WM_RELEASE_RESULT=WM_APP+11;
struct ReleaseCheck {unsigned generation;bool manual,previews;releases::Result result;};
std::atomic<unsigned> updateGeneration{0};
std::atomic<int> manualRequest{0};
releases::Result availableRelease;
void ReleaseResult(const ReleaseCheck& check){
    if(check.generation!=updateGeneration.load()||check.previews!=g_config.includePreviews||(!check.manual&&!g_config.autoUpdates))return;
    const auto& result=check.result;
    availableRelease=result;
    updater::Complete(result);
    if(!g_config.autoUpdates)return;
    if(!result.ok){settingsui::ReleaseStatus(L"GitHub недоступен. Повтор через 6 ч.",L"");return;}
    if(result.tag.empty()){
        settingsui::ReleaseStatus(check.previews?L"Пока нет выпусков":L"Стабильных выпусков пока нет",L"");return;
    }
    if(!releases::Newer(result.tag)){
        settingsui::ReleaseStatus(i18n::T(L"Новых версий нет · GitHub: ")+result.tag,L"");return;
    }
    auto caption=i18n::T(L"Доступна ")+result.tag+(result.preview?L" · Pre-release":L"");
    settingsui::ReleaseStatus(caption,result.tag);
    if(result.tag!=notifiedVersion&&!check.manual&&!updater::Skipped(result.tag)){
        updater::Show(g_hwnd,result,false,!ReadLightAppsTheme(),true);
        updateNotice.Show(i18n::T(L"BattSkyra · обновление"),caption+i18n::T(L" — посмотреть изменения"));
    }
    notifiedVersion=result.tag;
}
void WarnLow(const std::map<std::wstring,bool>& seen){
    std::vector<TrayEntry*> pending;
    std::wstring info;
    for(auto& [key,e]:g_entries){
        if(!seen.count(key)||!NeedsWarning(e,g_config.warningPercent)||!g_config.showBattery||IsHidden(key))continue;
        if(!info.empty())info+=L"\n";
        info+=e.st.name+L": "+std::to_wstring(e.st.percent)+L"%";
        pending.push_back(&e);
    }
    if(pending.empty()||!g_hwnd)return;
    auto title=i18n::T(L"Low battery");
    HICON icon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
    if(!TrayCall(warningVisible?NIM_MODIFY:NIM_ADD,warningId,icon,L"BattSkyra",title.c_str(),info)){
        ClearWarning();return;
    }
    warningVisible=true;
    for(auto* e:pending)e->lowWarned=true;
    if(!SetTimer(g_hwnd,warningTimer,45000,nullptr))ClearWarning();
}
constexpr UINT WM_HEADSETS=WM_APP+12;
HANDLE headsetCancel=nullptr;
std::atomic<unsigned> headsetGeneration{1};
std::atomic<bool> headsetEnabled{false};
void OnResults(std::vector<DeviceStatus>& results,bool headsetOnly=false) {
    std::map<std::wstring, bool> seen;
    for (auto& s : results) {
        auto& e = g_entries[s.key];
        if (!e.uid) e.uid = StableId(s.key);
        e.st = s;
        if (s.percent >= 0) e.lastPct = s.percent;
        e.lastSeen = GetTickCount64();
        seen[s.key] = true;
        ApplyEntry(e);
    }
    for (auto it = g_entries.begin(); it != g_entries.end();) {
        auto& e = it->second;
        if((it->first.rfind(L"hsc:",0)==0)!=headsetOnly){++it;continue;}
        // A missed battery query does not establish sleep: receivers can time out
        // even while the mouse is in use. Retain the last value without inventing
        // an asleep state; only a driver can explicitly report that state.
        bool inGrace = !seen.count(it->first) && e.st.graceSec > 0 && e.st.connected &&
                       GetTickCount64() - e.lastSeen < (ULONGLONG)e.st.graceSec * 1000;
        if (inGrace) {
            e.st.percent = -1;
            e.st.levelText.clear();
            ApplyEntry(e);
        }
        if (!seen.count(it->first) && !inGrace) {
            if (it->second.added) TrayDelete(it->second.uid);
            if (it->second.icon) DestroyIcon(it->second.icon);
            it = g_entries.erase(it);
        } else {
            ++it;
        }
    }
    WarnLow(seen);
    UpdatePlaceholder();
    UpdateWidget();
}

// Makes the actual display match the chosen mode; falls back to tray icons if the taskbar
// widget cannot be created (e.g. Explorer not ready yet). Called once a second.
void Reconcile() {
    bool alive = g_wantWidget && widget::Alive();
    if (g_wantWidget && !alive) alive = widget::Create(g_inst, g_hwnd, WM_WIDGET_CLICK, g_lightTaskbar);
    if (!g_wantWidget) widget::Destroy();
    bool changed = alive != g_useWidget;
    g_useWidget = alive;
    if (changed) {
        UpdateEnvironmentTray();
        for (auto& [k, e] : g_entries) ApplyEntry(e);
        UpdatePlaceholder();
        UpdateWidget();
    } else if (g_useWidget) {
        widget::Reposition();
    }
}

void SetMode(bool useWidget) {
    g_wantWidget = useWidget;
    SaveWidgetMode(useWidget);
    Reconcile();
}

void ReAddAll() {
    g_placeholder = false;
    g_environmentAdded[0]=g_environmentAdded[1]=false;UpdateEnvironmentTray();
    for (auto& [k, e] : g_entries) { e.added = false; ApplyEntry(e); }
    UpdatePlaceholder();
}

void RedrawAll() {
    UpdateEnvironmentTray();
    if (g_placeholderIcon) {
        DestroyIcon(g_placeholderIcon);
        g_placeholderIcon = nullptr;
        if (g_placeholder) { TrayDelete(PLACEHOLDER_ID); g_placeholder = false; }
    }
    for (auto& [k, e] : g_entries) { e.iconSig.clear(); ApplyEntry(e); }
    UpdatePlaceholder();
}

void ApplyColors(COLORREF color){g_config.taskbarColor=color;g_config.lockscreenColor=color;widget::SetColor(color);RedrawAll();UpdateWidget();}

void ShowDeviceMenu(){
 std::vector<popup::Row> rows{{ID_BACK,L"‹  Назад",L"",true}};g_menuDeviceKeys.clear();
 for(const auto&[key,entry]:g_entries){rows.push_back({ID_DEVICE_FIRST+(UINT)g_menuDeviceKeys.size(),entry.st.name+L" · "+StatusText(entry),entry.st.via,true,!IsHidden(key)});g_menuDeviceKeys.push_back(key);}
 if(g_menuDeviceKeys.empty())rows.push_back({0,L"Устройства пока не обнаружены"});
 rows.push_back({ID_MODE_WIDGET,L"На панели задач",L"Иконки и значения в одной строке",true,g_wantWidget});
 rows.push_back({ID_MODE_TRAY,L"Отдельные значки в трее",L"",true,!g_wantWidget});
 popup::Show(g_inst,g_hwnd,L"Устройства и отображение",rows);
}
void ShowMenu(){settingsui::SetSystemTheme(ReadLightAppsTheme());popup::Show(g_inst,g_hwnd,g_config.city.empty()?L"BattSkyra":L"BattSkyra · "+g_config.city,{{ID_REFRESH,L"Обновить данные"},{ID_DEVICES,L"Устройства и отображение  ›",L"",true},{ID_SETTINGS,L"Настройки"},{ID_EXIT,L"Выйти"}});}
void RequestWeather(bool invalidate){
    if(invalidate){
        ++weatherGeneration;
        rainNotice.Clear();lastRainLocation.clear();lastRain=0;
        g_environment={};g_environment.source=g_config.ActiveSource();g_environment.location=environment::LocationKey(g_config);
        g_environment.weather.detail=g_config.city.empty()?L"Выберите город":L"Обновляем погоду…";
    }
    auto config=std::make_shared<const WeatherRequest>(WeatherRequest{g_config,weatherGeneration});
    std::atomic_store(&weatherRequest,config);
    forceWeather=true;
    if(g_environmentEvt)SetEvent(g_environmentEvt);
}
void MenuCommand(UINT id){
 switch(id){
 case ID_REFRESH:SetEvent(g_refreshEvt);RequestWeather(false);return;
 case ID_DEVICES:ShowDeviceMenu();return;case ID_BACK:ShowMenu();return;
 case ID_MODE_WIDGET:SetMode(true);ShowDeviceMenu();return;
 case ID_MODE_TRAY:SetMode(false);ShowDeviceMenu();return;
 case ID_SETTINGS:settingsui::Show(g_inst,g_hwnd,WM_SETTINGS,g_displayItems,ProviderStatus());return;
 case ID_EXIT:PostMessageW(g_hwnd,WM_CLOSE,0,0);return;
 }
 if(id>=ID_DEVICE_FIRST&&id<ID_DEVICE_FIRST+g_menuDeviceKeys.size()){
  auto key=g_menuDeviceKeys[id-ID_DEVICE_FIRST];if(!g_hidden.erase(key))g_hidden.insert(key);SaveHidden();
  auto entry=g_entries.find(key);if(entry!=g_entries.end())ApplyEntry(entry->second);
  UpdatePlaceholder();UpdateWidget();ShowDeviceMenu();
 }
}

DWORD WINAPI EnvironmentWorker(LPVOID){
    environment::Client client;
    HANDLE events[]={g_stopEvt,g_environmentEvt};
    for(;;){
        bool force=forceWeather.exchange(false);
        auto request=std::atomic_load(&weatherRequest);
        if(!request||environment::Stopping())return 0;
        auto* result=new environment::Snapshot(client.Poll(request->settings,force));
        if(!PostMessageW(g_hwnd,WM_ENV,request->generation,(LPARAM)result))delete result;
        DWORD wait=WaitForMultipleObjects(2,events,FALSE,30000);
        if(wait==WAIT_OBJECT_0||wait==WAIT_FAILED)return 0;
    }
}
// Independent of weather polling, including when the weather widget is disabled.
HANDLE updateWorker=nullptr,updateEvent=nullptr;
std::atomic<int> updateChannel{0}; // 0 off, 1 stable, 2 stable and preview
void ConfigureUpdates(){
    int channel=g_config.autoUpdates?(g_config.includePreviews?2:1):0;
    if(updateChannel.exchange(channel)==channel)return;
    ++updateGeneration;manualRequest=0;updater::Close();availableRelease={};
    updateNotice.Clear();notifiedVersion.clear();
    settingsui::ReleaseStatus(channel?L"Проверяем GitHub…":L"Проверка отключена",L"");
    if(updateEvent)SetEvent(updateEvent);
}
DWORD WINAPI UpdateWorker(LPVOID){
    HANDLE events[]={g_stopEvt,updateEvent};DWORD wait=INFINITE;
    for(;;){
        DWORD wake=WaitForMultipleObjects(2,events,FALSE,wait);
        if(wake==WAIT_OBJECT_0||wake==WAIT_FAILED)return 0;
        unsigned generation=updateGeneration.load();
        int manual=manualRequest.exchange(0),channel=manual?manual:updateChannel.load();
        if(!channel){wait=INFINITE;continue;}
        auto result=releases::Check(channel==2);
        wait=updateChannel.load()?(result.ok?24:6)*3600000u:INFINITE;
        if(generation!=updateGeneration.load())continue;
        auto* message=new ReleaseCheck{generation,manual!=0,channel==2,std::move(result)};
        if(!PostMessageW(g_hwnd,WM_RELEASE_RESULT,0,(LPARAM)message))delete message;
    }
}

// ---- worker thread ----------------------------------------------------------------------------

DWORD WINAPI Worker(LPVOID) {
    for (;;) {
        const auto started=GetTickCount64();
        DeviceClaims claims;
        auto* v = new std::vector<DeviceStatus>(PollAllDevices(&claims));
        if (!PostMessageW(g_hwnd, WM_RESULTS, 0, (LPARAM)v)) delete v;
        // Never hold the main battery results waiting for the optional helper.
        auto generation=headsetGeneration.load();
        if(headsetEnabled.load()&&WaitForSingleObject(g_stopEvt,0)!=WAIT_OBJECT_0){
            auto* report=new hsc::Report(hsc::Poll(claims,g_stopEvt,headsetCancel));
            if(!PostMessageW(g_hwnd,WM_HEADSETS,generation,(LPARAM)report))delete report;
        }
        HANDLE hs[2] = { g_stopEvt, g_refreshEvt };
        auto elapsed=GetTickCount64()-started;
        DWORD interval=g_pollInterval.load();
        DWORD wait=WaitForMultipleObjects(2,hs,FALSE,elapsed<interval?interval-(DWORD)elapsed:1000);
        if(wait==WAIT_OBJECT_0||wait==WAIT_FAILED)return 0;
    }
}

void RefreshSoon(UINT ms) { SetTimer(g_hwnd, TIMER_DEBOUNCE, ms, nullptr); }

// Keep the message pump responsive while the workers drain. Do not tear down
// any of their shared state merely because a timeout has elapsed.
constexpr UINT_PTR TIMER_DRAIN=16;
bool closing=false;
HANDLE cleanupThread=nullptr;
DWORD WINAPI FinishWorkers(LPVOID){
    lockscreen::Stop();
    if(g_worker)while(WaitForSingleObject(g_worker,250)==WAIT_TIMEOUT){}
    ShutdownDevices();
    return 0;
}
bool WorkersFinished(){
    for(HANDLE thread:{g_worker,updateWorker,g_environmentWorker,cleanupThread})
        if(thread&&WaitForSingleObject(thread,0)!=WAIT_OBJECT_0)return false;
    return !environment::PendingNetworkJobs();
}
LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if(msg==WM_CLOSE || (msg==WM_ENDSESSION&&wp)){
        if(!closing){
            if(!SetTimer(h,TIMER_DRAIN,80,nullptr))return 0;
            closing=true;
            KillTimer(h,TIMER_WIDGET);KillTimer(h,TIMER_DEBOUNCE);
            SetEvent(g_stopEvt);environment::RequestStop();
            updater::Close();settingsui::Close();widget::Destroy();
            cleanupThread=CreateThread(nullptr,0,FinishWorkers,nullptr,0,nullptr);
        }
        return 0;
    }
    if(closing&&msg!=WM_DESTROY){
        if(msg==WM_TIMER&&wp==TIMER_DRAIN&&WorkersFinished()){
            KillTimer(h,TIMER_DRAIN);
            if(!cleanupThread)FinishWorkers(nullptr);
            DestroyWindow(h);return 0;
        }
        if(msg==WM_RESULTS)delete reinterpret_cast<std::vector<DeviceStatus>*>(lp);
        else if(msg==WM_HEADSETS)delete reinterpret_cast<hsc::Report*>(lp);
        else if(msg==WM_ENV)delete reinterpret_cast<environment::Snapshot*>(lp);
        else if(msg==WM_LOCK)delete reinterpret_cast<std::wstring*>(lp);
        else if(msg==WM_RELEASE_RESULT)delete reinterpret_cast<ReleaseCheck*>(lp);
        else return DefWindowProcW(h,msg,wp,lp);
        return 0;
    }
    if (msg == g_taskbarCreatedMsg && msg != 0) {  // Explorer restarted
        widget::Destroy();
        g_useWidget = false;
        ReAddAll();
        Reconcile();
        return 0;
    }
    switch (msg) {
        case WM_OPEN_SETTINGS:settingsui::SetSystemTheme(ReadLightAppsTheme());settingsui::Show(g_inst,g_hwnd,WM_SETTINGS,g_displayItems,ProviderStatus());return 0;
        case WM_COMMAND:MenuCommand(LOWORD(wp));return 0;
        case settingsui::LanguageChanged:g_config.language=settings::Load().language;RequestWeather(true);RedrawAll();UpdateWidget();UpdateEnvironmentTray();UpdatePlaceholder();SetEvent(g_environmentEvt);return 0;
        case settingsui::DateChanged:g_config.showDate=wp!=0;UpdateWidget();return 0;
        case settingsui::ColorsChanged:ApplyColors((COLORREF)wp);return 0;
        case updater::Open:
            if(availableRelease.ok&&releases::Newer(availableRelease.tag)&&(!availableRelease.preview||g_config.includePreviews)){
                updater::Show(h,availableRelease,false,!ReadLightAppsTheme());return 0;
            }
            [[fallthrough]];
        case updater::CheckNow:
            updater::Show(h,{},updateWorker!=nullptr,!ReadLightAppsTheme());
            if(updateWorker){
                ++updateGeneration;manualRequest=g_config.includePreviews?2:1;
                SetEvent(updateEvent);
            }
            return 0;
        case WM_RELEASE_RESULT:{auto* check=(ReleaseCheck*)lp;ReleaseResult(*check);delete check;return 0;}
        case settingsui::CheckHeadsets:
            if(headsetEnabled.load()){
                settingsui::HeadsetStatus({hsc::State::Checking});
                SetEvent(g_refreshEvt);
            }
            return 0;
        case WM_HEADSETS:{
            auto* report=reinterpret_cast<hsc::Report*>(lp);
            if(headsetEnabled.load()&&wp==headsetGeneration.load()&&report->state!=hsc::State::Cancelled){
                settingsui::HeadsetStatus(*report);
                OnResults(report->devices,true);
            }
            delete report;return 0;
        }
        case WM_SETTINGS:{
            auto next=settings::Load();
            bool reset=next.showWeather!=g_config.showWeather||next.city!=g_config.city||
                next.latitude!=g_config.latitude||next.longitude!=g_config.longitude||
                next.ActiveSource()!=g_config.ActiveSource()||next.language!=g_config.language||
                next.weatherApiKey!=g_config.weatherApiKey||next.accuweatherKey!=g_config.accuweatherKey;
            bool refresh=reset||next.weatherMinutes!=g_config.weatherMinutes;
            g_config=std::move(next);
            if(refresh)RequestWeather(reset);
            if(headsetEnabled.exchange(g_config.headsetControl)!=g_config.headsetControl){
                ++headsetGeneration;
                if(g_config.headsetControl){ResetEvent(headsetCancel);settingsui::HeadsetStatus({hsc::State::Checking});}
                else{SetEvent(headsetCancel);settingsui::HeadsetStatus({hsc::State::Disabled});
                    std::vector<DeviceStatus> none;OnResults(none,true);}
            }
            ConfigureUpdates();widget::SetCardTransparency(g_config.cardTransparency);i18n::Configure(g_config.language);g_pollInterval=g_config.batteryMinutes*60000u;ApplyColors(g_config.taskbarColor);SetEvent(g_refreshEvt);return 0;
        }
        case WM_ENV:{
            std::unique_ptr<environment::Snapshot> result(reinterpret_cast<environment::Snapshot*>(lp));
            if(wp!=weatherGeneration||!SameWeather(*result))return 0;
            g_environment=std::move(*result);CheckNotices(g_environment);UpdateEnvironmentTray();UpdateWidget();UpdatePlaceholder();return 0;
        }
        case WM_LOCK:{auto* result=(std::wstring*)lp;g_lockStatus=*result;delete result;settingsui::Update(g_displayItems,ProviderStatus());return 0;}
        case WM_RESULTS: {
            auto* v = reinterpret_cast<std::vector<DeviceStatus>*>(lp);
            OnResults(*v);
            delete v;
            return 0;
        }
        case WM_TRAY:
            if(LOWORD(lp)==NIN_BALLOONUSERCLICK&&HIWORD(lp)==updateNotice.id&&g_config.autoUpdates&&releases::Newer(notifiedVersion)){
                PostMessageW(h,updater::Open,0,0);return 0;
            }
            switch (LOWORD(lp)) {
                case WM_CONTEXTMENU:
                case NIN_SELECT:
                case NIN_KEYSELECT: ShowMenu(); break;
            }
            return 0;
        case WM_WIDGET_CLICK:
            ShowMenu();
            return 0;
        case WM_DEVICECHANGE:
            if (wp == DBT_DEVICEARRIVAL || wp == DBT_DEVICEREMOVECOMPLETE) RefreshSoon(2500);
            return TRUE;
        case WM_POWERBROADCAST:
            if (wp == PBT_APMRESUMEAUTOMATIC){RefreshSoon(5000);SetTimer(h,17,5000,nullptr);}
            return TRUE;
        case WM_TIMER:
            if(wp==17){KillTimer(h,17);RequestWeather(false);}
            if(wp==rainNotice.timer)rainNotice.Clear();
            if(wp==updateNotice.timer)updateNotice.Clear();
            if(wp==warningTimer)ClearWarning();
            if (wp == TIMER_DEBOUNCE) { KillTimer(h, TIMER_DEBOUNCE); SetEvent(g_refreshEvt); }
            if (wp == TIMER_WIDGET){Reconcile();if(g_config.showDate&&g_lastDate!=appdate::Current())UpdateWidget();}
            return 0;
        case WM_TIMECHANGE:if(g_config.showDate)UpdateWidget();return 0;
        case WM_SETTINGCHANGE:
            if (lp && !lstrcmpW((LPCWSTR)lp, L"ImmersiveColorSet")) {
                bool light = ReadLightTaskbar();
                if (light != g_lightTaskbar) { g_lightTaskbar = light; RedrawAll(); widget::SetLightTheme(light); }
                settingsui::SetSystemTheme(ReadLightAppsTheme());
            }
            return 0;
        case WM_DESTROY:
            rainNotice.Clear();updateNotice.Clear();ClearWarning();
            if(cleanupThread){CloseHandle(cleanupThread);cleanupThread=nullptr;}
            for(int i=0;i<2;++i){if(g_environmentAdded[i])TrayDelete(2+i);if(g_environmentIcons[i])DestroyIcon(g_environmentIcons[i]);}
            for (auto& [k, e] : g_entries) {
                if (e.added) TrayDelete(e.uid);
                if (e.icon) DestroyIcon(e.icon);
            }
            
            if (g_placeholder) TrayDelete(PLACEHOLDER_ID);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// `BattSkyra.exe --list` prints what it finds, `--dump` every HID collection.
int ListToConsole(bool dump) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!out || out == INVALID_HANDLE_VALUE) {
        if (AttachConsole(ATTACH_PARENT_PROCESS)) out = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    }
    auto write = [&](const std::wstring& s) {
        int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
        std::string u(n, 0);
        WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), u.data(), n, nullptr, nullptr);
        DWORD w;
        WriteFile(out, u.data(), (DWORD)u.size(), &w, nullptr);
    };
    if (dump) {
        write(DumpHidCollections());
        return 0;
    }
    DeviceClaims claims;
    auto list = PollAllDevices(&claims);
    if(settings::Load().headsetControl){
        auto extra=hsc::Poll(claims,nullptr,nullptr);
        list.insert(list.end(),extra.devices.begin(),extra.devices.end());
    }
    if (list.empty()) write(L"No devices with battery info found.\n");
    for (auto& s : list) {
        std::wstring line = s.name + L"  [" + s.via + L"]  ";
        if (!s.connected) line += L"off / not connected";
        else if (s.asleep) line += L"asleep";
        else if (!s.levelText.empty()) line += s.levelText;
        else if (s.percent >= 0) line += std::to_wstring(s.percent) + L"%";
        else line += L"unknown";
        if (s.charging) line += L", charging";
        if (s.millivolts) line += L", " + std::to_wstring(s.millivolts) + L" mV";
        write(line + L"   (" + s.key + L")\n");
    }
    return 0;
}

}  // namespace

// A disappearing window alone is not sufficient: the installer must only
// replace the executable once the process has released its mapped files.
static int CloseAndWait(HWND target,DWORD timeout){
    DWORD pid=0;GetWindowThreadProcessId(target,&pid);
    if(!pid||pid==GetCurrentProcessId())return 2;
    HANDLE process=OpenProcess(SYNCHRONIZE,FALSE,pid);
    if(!process)return 2;
    bool done=PostMessageW(target,WM_CLOSE,0,0)&&WaitForSingleObject(process,timeout)==WAIT_OBJECT_0;
    CloseHandle(process);return done?0:3;
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmdLine, int) {
    if (cmdLine && wcsstr(cmdLine, L"--list")) return ListToConsole(false);
    if (cmdLine && wcsstr(cmdLine, L"--dump")) return ListToConsole(true);
    if (cmdLine && !_wcsicmp(cmdLine,L"--quit")) {
        HWND w=FindWindowW(L"BattSkyWnd",nullptr);
        if(!w){
            HANDLE running=OpenMutexW(SYNCHRONIZE,FALSE,L"Local\\BattSkyTray");
            if(!running)return GetLastError()==ERROR_FILE_NOT_FOUND?0:2;
            CloseHandle(running);return 2;
        }
        return CloseAndWait(w,25000);
    }
    if(cmdLine && !_wcsicmp(cmdLine,L"--restore-lockscreen")){
        HANDLE guard=CreateMutexW(nullptr,TRUE,L"Local\\BattSkyTray");
        if(!guard)return 2;
        if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(guard);return 2;}
        int result=lockscreen::RestoreForUninstall();
        ReleaseMutex(guard);CloseHandle(guard);return result;
    }
    g_inst = inst;

    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\BattSkyTray");
    if(!mutex)return 2;
    if (GetLastError() == ERROR_ALREADY_EXISTS){if(cmdLine&&wcsstr(cmdLine,L"--settings"))PostMessageW(FindWindowW(L"BattSkyWnd",nullptr),WM_OPEN_SETTINGS,0,0);CloseHandle(mutex);return 0;}
    Gdiplus::GdiplusStartupInput graphicsInput;ULONG_PTR graphicsToken=0;Gdiplus::GdiplusStartup(&graphicsToken,&graphicsInput,nullptr);
    g_config=settings::Load();
    i18n::Configure(g_config.language);
    g_pollInterval=g_config.batteryMinutes*60000u;

    g_lightTaskbar = ReadLightTaskbar();
    g_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.hIconSm=wc.hIcon;
    wc.lpszClassName = L"BattSkyWnd";
    RegisterClassExW(&wc);
    // A hidden top-level window (not message-only) so it receives the TaskbarCreated broadcast.
    g_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, kAppName, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    if (!g_hwnd) return 1;

    DEV_BROADCAST_DEVICEINTERFACE_W filter{ sizeof(filter) };
    filter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
    filter.dbcc_classguid = GUID_DEVINTERFACE_HID;
    HDEVNOTIFY notify = RegisterDeviceNotificationW(g_hwnd, &filter, DEVICE_NOTIFY_WINDOW_HANDLE);

    g_refreshEvt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_stopEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_environmentEvt=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!g_refreshEvt||!g_stopEvt||!g_environmentEvt)return 2;
    lockscreen::Start(g_hwnd,WM_LOCK);
    widget::SetCardTransparency(g_config.cardTransparency);
    widget::SetColor(g_config.taskbarColor);
    g_wantWidget = LoadWidgetMode();
    LoadHidden();
    Reconcile();
    UpdatePlaceholder();  // something to click on until the first poll finishes
    SetTimer(g_hwnd, TIMER_WIDGET, 1000, nullptr);
    headsetEnabled=g_config.headsetControl;
    headsetCancel=CreateEventW(nullptr,TRUE,!g_config.headsetControl,nullptr);
    settingsui::HeadsetStatus({g_config.headsetControl?hsc::State::Checking:hsc::State::Disabled});
    g_worker = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);

    updateEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(updateEvent)updateWorker=CreateThread(nullptr,0,UpdateWorker,nullptr,0,nullptr);
    ConfigureUpdates();
    if(!updateWorker)settingsui::ReleaseStatus(L"Проверка недоступна",L"");
    RequestWeather(true);ResetEvent(g_environmentEvt);
    g_environmentWorker=CreateThread(nullptr,0,EnvironmentWorker,nullptr,0,nullptr);
    if((cmdLine&&wcsstr(cmdLine,L"--settings"))||(g_config.showWeather&&g_config.city.empty()))PostMessageW(g_hwnd,WM_OPEN_SETTINGS,0,0);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if(updater::Translate(&m)||settingsui::Translate(&m))continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    // drain results posted after shutdown started
    if(headsetCancel)CloseHandle(headsetCancel);
    while(PeekMessageW(&m,nullptr,WM_HEADSETS,WM_HEADSETS,PM_REMOVE))delete reinterpret_cast<hsc::Report*>(m.lParam);
    while (PeekMessageW(&m, nullptr, WM_RESULTS, WM_RESULTS, PM_REMOVE)) delete reinterpret_cast<std::vector<DeviceStatus>*>(m.lParam);
    while(PeekMessageW(&m,nullptr,WM_ENV,WM_ENV,PM_REMOVE))delete (environment::Snapshot*)m.lParam;
    while(PeekMessageW(&m,nullptr,WM_LOCK,WM_LOCK,PM_REMOVE))delete (std::wstring*)m.lParam;
    if (notify) UnregisterDeviceNotification(notify);
    if (g_worker) CloseHandle(g_worker);
    while(PeekMessageW(&m,nullptr,WM_RELEASE_RESULT,WM_RELEASE_RESULT,PM_REMOVE))delete (ReleaseCheck*)m.lParam;
    if(updateWorker)CloseHandle(updateWorker);
    if(updateEvent)CloseHandle(updateEvent);
    if(g_environmentWorker)CloseHandle(g_environmentWorker);
    CloseHandle(g_stopEvt);CloseHandle(g_refreshEvt);CloseHandle(g_environmentEvt);
    Gdiplus::GdiplusShutdown(graphicsToken);
    ReleaseMutex(mutex);CloseHandle(mutex);
    return 0;
}
