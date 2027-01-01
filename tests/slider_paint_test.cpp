// Regression: moving the thumb back and forth must produce exactly the same
// pixels as painting its final position once onto a fresh surface.
#include "../src/settings_ui.cpp"
#include <cassert>
#include <cstdio>
// Stub persistence so this UI regression never changes the user's settings.
static bool savedDate=false;static int dateSaves=0,dateEvents=0;static bool notifiedDate=false;
namespace settings {
AppSettings Load(){return AppSettings{};}
bool Save(const AppSettings&,std::wstring&){return true;}
bool SaveColors(COLORREF,std::wstring&){return true;}
bool SaveLanguage(const std::wstring&,std::wstring&){return true;}
bool SaveThemeMode(int,std::wstring&){return true;}
bool SaveDate(bool enabled,std::wstring&){savedDate=enabled;++dateSaves;return true;}
}
LRESULT CALLBACK OwnerProc(HWND h,UINT msg,WPARAM w,LPARAM l){if(msg==settingsui::DateChanged){notifiedDate=w!=0;++dateEvents;return 0;}return DefWindowProcW(h,msg,w,l);}
struct Surface {
 HDC dc=CreateCompatibleDC(nullptr);void* pixels=nullptr;HBITMAP bitmap;HGDIOBJ old;
 Surface(int w,int h){BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);old=SelectObject(dc,bitmap);memset(pixels,0,(size_t)w*h*4);}
 ~Surface(){SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);}
};
int main(){
 Gdiplus::GdiplusStartupInput input;ULONG_PTR token;assert(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
 instance=GetModuleHandleW(nullptr);draft=AppSettings{};
 INITCOMMONCONTROLSEX common{sizeof(common),ICC_WIN95_CLASSES|ICC_LINK_CLASS};InitCommonControlsEx(&common);
 WNDCLASSW wc{};wc.lpfnWndProc=Proc;wc.hInstance=instance;wc.lpszClassName=L"WedguSliderPaintTest";RegisterClassW(&wc);
 WNDCLASSW ownerClass{};ownerClass.lpfnWndProc=OwnerProc;ownerClass.hInstance=instance;ownerClass.lpszClassName=L"WedguDateEventTest";RegisterClassW(&ownerClass);owner=CreateWindowExW(0,ownerClass.lpszClassName,L"",WS_POPUP,-4000,-4000,1,1,nullptr,nullptr,instance,nullptr);assert(owner);
 HWND parent=CreateWindowExW(0,wc.lpszClassName,L"",WS_POPUP|WS_CLIPCHILDREN,-4000,-4000,1000,900,nullptr,nullptr,instance,nullptr);assert(parent);
 Page(2);
 auto visible=[](HWND h){return (GetWindowLongPtrW(h,GWL_STYLE)&WS_VISIBLE)!=0;};
 auto click=[&](int id){SendMessageW(parent,WM_COMMAND,id,(LPARAM)GetDlgItem(parent,id));};
 assert(!Checked(ENABLE_API)&&!Checked(ENABLE_ACCU)&&!visible(weatherApiEdit)&&!visible(accuEdit));
 click(ENABLE_API);assert(visible(weatherApiEdit)&&!visible(accuEdit));
 SetWindowTextW(weatherApiEdit,L"dummy");click(WEATHER_OPEN);assert(draft.weatherSource==0);
 click(ENABLE_ACCU);assert(visible(accuEdit)&&visible(weatherApiEdit));
 click(ENABLE_API);assert(!visible(weatherApiEdit)&&visible(accuEdit)&&draft.weatherSource==2);
 click(WEATHER_ACCU);assert(draft.weatherSource==1);click(ENABLE_ACCU);assert(draft.weatherSource==2);
 click(ENABLE_API);assert(Text(WEATHERAPI_KEY)==L"dummy");click(ENABLE_API);Page(0);
 puts("Optional provider toggles passed");
 click(NAV_HSC);assert(page==4&&Checked(HSC_ON));
 settingsui::HeadsetStatus({hsc::State::Missing});assert(Text(HSC_STATUS)==L"Компонент не установлен");
 settingsui::HeadsetStatus({hsc::State::Empty});assert(Text(HSC_STATUS).find(L"4.4.0")!=std::wstring::npos);
 click(HSC_ON);assert(!Checked(HSC_ON)&&!IsWindowEnabled(GetDlgItem(parent,HSC_TEST)));
 click(HSC_ON);assert(IsWindowEnabled(GetDlgItem(parent,HSC_TEST)));Page(0);
 puts("Headsets page, switch, status and scan button passed");
 assert(Checked(RAIN_ALERTS));click(RAIN_ALERTS);assert(!Checked(RAIN_ALERTS));
 Page(3);assert(Checked(AUTO_UPDATES)&&Checked(PREVIEW_UPDATES));
 assert(Text(RELEASE_PAGE)==i18n::T(L"Проверить сейчас"));
 settingsui::ReleaseStatus(L"GitHub: v0.3.3",L"v0.3.3");assert(Text(UPDATE_STATUS)==L"GitHub: v0.3.3");
 click(AUTO_UPDATES);assert(!Checked(AUTO_UPDATES)&&!IsWindowEnabled(GetDlgItem(parent,PREVIEW_UPDATES)));
 click(AUTO_UPDATES);assert(IsWindowEnabled(GetDlgItem(parent,PREVIEW_UPDATES)));
 click(PREVIEW_UPDATES);assert(!Checked(PREVIEW_UPDATES));click(PREVIEW_UPDATES);Page(0);
 puts("Automatic release settings and status passed");
 WidgetItem device,weather;device.percent=20;device.kind=DeviceKind::Mouse;
 weather.type=WidgetType::Weather;weather.condition=33;weather.text=L"-19°C";previewItems={device,weather};
 int pw=P(822),ph=P(90);Surface a(pw,ph),b(pw,ph);
 {Graphics g(a.dc);StripPreview(g,a.dc);}click(SHOW_WEATHER);
 {Graphics g(b.dc);StripPreview(g,b.dc);}GdiFlush();
 assert(memcmp(a.pixels,b.pixels,(size_t)pw*ph*4)!=0);click(SHOW_WEATHER);
 puts("Live strip updates and precipitation switch passed");
 std::vector<RECT> widgetBounds;
 for(const auto& c:controls)if(c.page==0){
    RECT box,overlap;assert(GetWindowRect(c.h,&box));
    MapWindowPoints(nullptr,parent,(POINT*)&box,2);
    assert(box.left>=P(216)&&box.right<=P(798)+1&&box.top>=P(100)&&box.bottom<=P(598)+1);
    for(auto prev:widgetBounds)assert(!IntersectRect(&overlap,&box,&prev));
    widgetBounds.push_back(box);
 }
 puts("Widget controls fit inside cards without overlap");
 for(int dpi:{96,120,144,168,192})for(int h:{720,768,1080,1440}){
    int work=h-MulDiv(48,dpi,96),width=h==768?1366:1920;
    auto fit=bounds::Settings(dpi,width,work,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX);
    assert(fit.height<=work&&fit.width<=width);
    int scale=bounds::CardDpi(dpi,width-32,work-32,525);
    assert(MulDiv(525,scale,96)<=work-32);
 }
 SetText(CITY,L"DPI sample");
 for(int dpi:{120,144,192,96}){
    FitSettings(parent,dpi,RECT{0,0,1366,672},0,0);
    RECT rc{},save{};GetWindowRect(parent,&rc);GetWindowRect(GetDlgItem(parent,SAVE),&save);
    assert(rc.bottom<=672&&save.bottom<=rc.bottom&&Text(CITY)==L"DPI sample");
 }
 FitSettings(parent,96,RECT{-4000,-4000,-2000,-2000},-4000,-4000);
 puts("Settings reflow, draft preservation, five-device card and DPI limits passed");
 HWND maxLabel=GetDlgItem(parent,702);
 RECT valueRect{},maxRect{};
 assert(maxLabel&&GetWindowRect(maxLabel,&maxRect)&&GetWindowRect(GetDlgItem(parent,701),&valueRect));
 assert((GetWindowLongPtrW(maxLabel,GWL_STYLE)&SS_TYPEMASK)==SS_RIGHT);
 assert(maxRect.right==valueRect.right);
 puts("Battery endpoint right-aligned with current value");
 HWND transparency=GetDlgItem(parent,CARD_ALPHA);
 assert(transparency&&Text(CARD_PERCENT)==L"14%");
 for(int level:{0,35,70,14}){
    SendMessageW(transparency,TBM_SETPOS,TRUE,level);
    SendMessageW(parent,WM_HSCROLL,TB_THUMBTRACK,(LPARAM)transparency);
    assert(draft.cardTransparency==level&&Text(CARD_PERCENT)==std::to_wstring(level)+L"%");
 }
 for(int id:{BATTERY,LOCK_SCALE,CARD_ALPHA}){
  HWND slider=GetDlgItem(parent,id);RECT r;GetClientRect(slider,&r);Surface swept(r.right,r.bottom),fresh(r.right,r.bottom);
  int low=(int)SendMessageW(slider,TBM_GETRANGEMIN,0,0),high=(int)SendMessageW(slider,TBM_GETRANGEMAX,0,0);
  for(int sweep=0;sweep<3;++sweep){for(int pos=low;pos<=high;pos+=2){SendMessageW(slider,TBM_SETPOS,FALSE,pos);PaintSlider(slider,swept.dc);}for(int pos=high;pos>=low;pos-=3){SendMessageW(slider,TBM_SETPOS,FALSE,pos);PaintSlider(slider,swept.dc);}}
  SendMessageW(slider,TBM_SETPOS,FALSE,(low+high)/2);PaintSlider(slider,swept.dc);PaintSlider(slider,fresh.dc);GdiFlush();assert(memcmp(swept.pixels,fresh.pixels,(size_t)r.right*r.bottom*4)==0);
 }
 assert(!Checked(SHOW_DATE));
 SendMessageW(parent,WM_COMMAND,SHOW_DATE,(LPARAM)GetDlgItem(parent,SHOW_DATE));assert(Checked(SHOW_DATE)&&savedDate&&notifiedDate&&dateSaves==1&&dateEvents==1);
 SendMessageW(parent,WM_COMMAND,SHOW_DATE,(LPARAM)GetDlgItem(parent,SHOW_DATE));assert(!Checked(SHOW_DATE)&&!savedDate&&!notifiedDate&&dateSaves==2&&dateEvents==2);
 // Language switches must preserve edits and change only language persistence.
 SetText(CITY,L"Paris");SetText(WEATHERAPI_KEY,L"unsaved-test-key");SendDlgItemMessageW(parent,BATTERY,TBM_SETPOS,TRUE,37);checks[SHOW_WEATHER]=false;
 for(const auto&language:i18n::Languages()){ChangeLanguage(language.code);assert(i18n::Code()==i18n::Resolve(language.code));assert(Text(CITY)==L"Paris");assert(Text(WEATHERAPI_KEY)==L"unsaved-test-key");assert(SendDlgItemMessageW(parent,BATTERY,TBM_GETPOS,0,0)==37);assert(!Checked(SHOW_WEATHER));assert(page==3);for(auto&control:controls){RECT bounds;GetWindowRect(control.h,&bounds);MapWindowPoints(nullptr,parent,(POINT*)&bounds,2);assert(bounds.left>=0&&bounds.right<=MulDiv(822,GetDpiForWindow(parent),96)+1);} }
 i18n::Configure(L"en");
 DestroyWindow(owner);
 DestroyWindow(parent);Gdiplus::GdiplusShutdown(token);puts("All three sliders repaint cleanly after repeated sweeps; no residual thumb pixels. Date toggle saves and notifies immediately.");
}
