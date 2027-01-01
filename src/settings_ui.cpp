#include "layout_bounds.h"
#include "updater.h"
#include "settings_ui.h"
#include "releases.h"
#include "i18n.h"
#include "provider_links.h"
#include "typography.h"
#include "branding.h"
#include "color_picker.h"
#include "appearance.h"
#include "location_service.h"
#include "app_date.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <algorithm>
#include <map>

namespace {
using namespace Gdiplus;
HWND window=nullptr,owner=nullptr,preview=nullptr;HINSTANCE instance;UINT applied;
HFONT font=nullptr,smallFont=nullptr,titleFont=nullptr,semibold=nullptr;AppSettings draft;
std::vector<WidgetItem> previewItems;std::wstring currentStatus;int page=0;
enum {CITY=201,LAT,LON,BATTERY,LOCK_SCALE,SHOW_BATTERY,SHOW_WEATHER,LOCK_ON,WEATHERAPI_KEY,ACCU_KEY,WEATHERAPI_LINK,ACCU_LINK,TASK_COLOR,LOCK_COLOR,RESET_SIZE,SAVE,CANCEL,NAV_GENERAL,NAV_LOCK,NAV_SERVICES,NAV_ABOUT,NAV_HSC,TASK_AUTO,LOCK_AUTO,WEATHER_SOURCE,TASK_PICK,LOCK_PICK,WEATHER_OPEN,WEATHER_ACCU,WEATHER_INTERVAL,WEATHER_5,WEATHER_15,WEATHER_30,WEATHER_60,SHOW_DATE,AUTOSTART,LOCATION_MODE,LOCATION_FIND,LOCATION_MANUAL,LOCATION_AUTO,LOCATION_STATUS,LANGUAGE,GITHUB_LINK,UPSTREAM_LINK,THEME_MODE,THEME_SYSTEM,THEME_LIGHT,THEME_DARK,METEO_SOURCE,ENABLE_API,ENABLE_ACCU,WARN_LEVEL,RAIN_ALERTS,AUTO_UPDATES,PREVIEW_UPDATES,UPDATE_STATUS,RELEASE_PAGE,CARD_ALPHA,CARD_PERCENT,HSC_ON,HSC_TEST,HSC_STATUS,HSC_COUNT,HSC_LINK,WARN_FIRST=410};
constexpr int LANGUAGE_FIRST=600;
constexpr UINT_PTR LOCATION_TIMER=91;constexpr int LOCATION_FIRST=500;
std::shared_ptr<location::Job> locationJob;std::vector<environment::Place> cityMatches;std::wstring resolvedCity;bool locationReady=true,pendingSave=false;
HWND weatherApiEdit=nullptr,weatherApiLink=nullptr,accuEdit=nullptr,accuLink=nullptr,weatherIntervalLabel=nullptr,weatherIntervalButton=nullptr,weatherKeysNote=nullptr;
constexpr UINT COLOR_CHOSEN=WM_APP+31,COLOR_SAMPLE=WM_APP+32;
constexpr int TASK_SWATCH=300,LOCK_SWATCH=310;
const COLORREF presets[]={RGB(248,248,250),RGB(155,160,171),RGB(38,41,48),RGB(245,220,153),RGB(234,182,204),RGB(164,218,211)};
const wchar_t* presetNames[]={L"Белый",L"Серый",L"Чёрный",L"Пастельный жёлтый",L"Пастельный розовый",L"Пастельный бирюзовый"};
bool sampling=false;int sampleTarget=0;COLORREF sampleColor=RGB(255,255,255);
struct Control{HWND h;int page;bool surface;int x,y,w,height;};std::vector<Control> controls;std::map<int,bool> checks;
COLORREF panel=RGB(248,248,250),ink=RGB(39,41,47),muted=RGB(126,128,137),accent=RGB(0,122,255),cardColor=RGB(255,255,255),sideColor=RGB(242,243,246),lineColor=RGB(240,240,243),fieldColor=RGB(245,245,248),navColor=RGB(242,243,246),navSelected=RGB(225,227,234),controlColor=RGB(230,230,235);
bool systemLight=true,windowsLight=true;HBRUSH panelBrush=nullptr,cardBrush=nullptr,fieldBrush=nullptr;
int X(int x,int width){return i18n::RTL()?822-x-width:x;}
int layoutDpi=0;
int UiDpi(){return layoutDpi?layoutDpi:(int)GetDpiForWindow(window);}
int P(int n){return MulDiv(n,UiDpi(),96);}
Color C(COLORREF c){return Color(255,GetRValue(c),GetGValue(c),GetBValue(c));}
void Round(Graphics&g,RectF r,float radius,Color color){GraphicsPath path;float d=radius*2;path.AddArc(r.X,r.Y,d,d,180,90);path.AddArc(r.GetRight()-d,r.Y,d,d,270,90);path.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0,90);path.AddArc(r.X,r.GetBottom()-d,d,d,90,90);path.CloseFigure();SolidBrush b(color);g.FillPath(&b,&path);}
// Native trackbars invalidate only the old/new native thumb bounds. Our round
// thumb extends past those bounds, so paint the whole control as one buffered frame.
void PaintSlider(HWND h,HDC destination){
 RECT r;GetClientRect(h,&r);if(r.right<=0||r.bottom<=0)return;
 HDC buffer=CreateCompatibleDC(destination);HBITMAP bitmap=CreateCompatibleBitmap(destination,r.right,r.bottom);
 HGDIOBJ old=SelectObject(buffer,bitmap);HBRUSH sliderBg=CreateSolidBrush(cardColor);FillRect(buffer,&r,sliderBg);DeleteObject(sliderBg);
 {
  Graphics g(buffer);g.SetSmoothingMode(SmoothingModeAntiAlias);
  RECT channel{},thumb{};SendMessageW(h,TBM_GETCHANNELRECT,0,(LPARAM)&channel);SendMessageW(h,TBM_GETTHUMBRECT,0,(LPARAM)&thumb);
  float centerX=(thumb.left+thumb.right)/2.f,centerY=(channel.top+channel.bottom)/2.f;
  RectF track((float)channel.left,centerY-P(1),(float)(channel.right-channel.left),(float)P(3));
  Round(g,track,track.Height/2,C(lineColor));
  float filled=std::clamp(centerX-track.X,0.f,track.Width);
  if(filled>0)Round(g,RectF(track.X,track.Y,filled,track.Height),std::min(track.Height,filled)/2,C(accent));
  float diameter=(float)P(14),x=centerX-diameter/2,y=centerY-diameter/2;
  SolidBrush white(C(systemLight?RGB(255,255,255):RGB(218,220,225)));g.FillEllipse(&white,x,y,diameter,diameter);
  Pen border(C(muted),1);g.DrawEllipse(&border,x+.5f,y+.5f,diameter-1,diameter-1);
 }
 BitBlt(destination,0,0,r.right,r.bottom,buffer,0,0,SRCCOPY);
 SelectObject(buffer,old);DeleteObject(bitmap);DeleteDC(buffer);
}
LRESULT CALLBACK SliderProc(HWND h,UINT message,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR){
 if(message==WM_PAINT){InvalidateRect(h,nullptr,FALSE);PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);PaintSlider(h,dc);EndPaint(h,&ps);return 0;}
 if(message==WM_PRINTCLIENT){PaintSlider(h,(HDC)w);return 0;}
 if(message==WM_ERASEBKGND)return 1;
 if(message==WM_NCDESTROY)RemoveWindowSubclass(h,SliderProc,id);
 return DefSubclassProc(h,message,w,l);
}
void Write(HDC dc,const std::wstring&t,RECT r,HFONT f,COLORREF c,UINT flags=DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS){auto old=SelectObject(dc,f);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);flags|=DT_NOPREFIX;auto translated=i18n::Detail(t);if(i18n::RTL()){flags|=DT_RTLREADING;if(!(flags&DT_CENTER))flags=(flags&~DT_RIGHT)|DT_RIGHT;}DrawTextW(dc,translated.c_str(),-1,&r,flags);SelectObject(dc,old);}
void TextAt(HDC dc,const std::wstring&t,int x,int y,int w,int h,HFONT f,COLORREF c,UINT flags=DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS){x=X(x,w);RECT r{P(x),P(y),P(x+w),P(y+h)};Write(dc,t,r,f,c,flags);}
HWND Add(const wchar_t*cls,const wchar_t*text,DWORD style,int id,int x,int y,int w,int h,int tab,bool surface=true){if(wcscmp(cls,L"STATIC")==0){style|=SS_NOPREFIX;if(h<=26)style|=SS_CENTERIMAGE;}auto translated=wcscmp(cls,L"EDIT")==0?std::wstring(text):i18n::T(text);DWORD ex=i18n::RTL()&&id!=WEATHERAPI_KEY&&id!=ACCU_KEY?WS_EX_RTLREADING:0;if(i18n::RTL()&&wcscmp(cls,L"STATIC")==0)style|=SS_RIGHT;if(i18n::RTL()&&id==CITY)style|=ES_RIGHT;HWND c=CreateWindowExW(ex,cls,translated.c_str(),WS_CHILD|WS_VISIBLE|style,P(X(x,w)),P(y),P(w),P(h),window,(HMENU)(INT_PTR)id,instance,nullptr);SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);controls.push_back({c,tab,surface,x,y,w,h});if(wcscmp(cls,TRACKBAR_CLASSW)==0)SetWindowSubclass(c,SliderProc,1,0);return c;}
HWND Label(const wchar_t*text,int x,int y,int w,int tab,bool secondary=false,int h=24,bool surface=true){HWND c=Add(L"STATIC",text,0,0,x,y,w,h,tab,surface);if(secondary)SendMessageW(c,WM_SETFONT,(WPARAM)smallFont,TRUE);SetWindowLongPtrW(c,GWLP_USERDATA,secondary);return c;}
HWND Button(int id,const wchar_t*text,int x,int y,int w,int tab){return Add(L"BUTTON",text,BS_OWNERDRAW|WS_TABSTOP,id,x,y,w,30,tab,false);}
void Palette(bool lock,int y,int tab){int first=lock?LOCK_SWATCH:TASK_SWATCH;for(int i=0;i<6;++i)Add(L"BUTTON",presetNames[i],BS_OWNERDRAW|WS_TABSTOP,first+i,lock?236+i*40:418+i*34,y,28,28,tab);Add(L"BUTTON",L"Другой цвет",BS_OWNERDRAW|WS_TABSTOP,lock?LOCK_COLOR:TASK_COLOR,lock?500:628,y-1,30,30,tab);Add(L"BUTTON",L"Пипетка",BS_OWNERDRAW|WS_TABSTOP,lock?LOCK_PICK:TASK_PICK,lock?548:664,y-1,30,30,tab);}
void Toggle(int id,const wchar_t*text,bool value,int y,int tab){checks[id]=value;Label(text,232,y,420,tab);Add(L"BUTTON",text,BS_OWNERDRAW|WS_TABSTOP,id,736,y-2,42,28,tab);}
bool Checked(int id){return checks[id];}
void SetText(int id,const std::wstring&s){auto t=id==CITY?s:i18n::Detail(s);SetDlgItemTextW(window,id,t.c_str());}
std::wstring Text(int id){HWND h=GetDlgItem(window,id);int n=GetWindowTextLengthW(h);std::wstring t(n+1,0);GetWindowTextW(h,t.data(),n+1);t.resize(n);return t;}
const wchar_t* SourceName(){return draft.weatherSource==0?L"WeatherAPI.com":draft.weatherSource==1?L"AccuWeather":L"Open-Meteo";}
std::wstring WarningText(){return draft.warningPercent?std::to_wstring(draft.warningPercent)+L"%":L"Выключено";}
std::wstring updateText=L"Проверяем GitHub…",updateTag;
hsc::Report headsetReport;
void HeadsetControls(){
    if(!window||!GetDlgItem(window,HSC_TEST))return;
    bool enabled=Checked(HSC_ON),pending=enabled!=draft.headsetControl;
    const wchar_t* info=L"";
    using State=hsc::State;
    switch(headsetReport.state){
        case State::Ready:case State::Empty: info=L"Компонент проверен · HeadsetControl 4.4.0";break;
        case State::Missing:info=L"Компонент не установлен";break;
        case State::Invalid:info=L"Файл не прошёл проверку SHA-256. Запуск отменён.";break;
        case State::Timeout:info=L"Время ожидания истекло";break;
        case State::Failed:info=L"Не удалось получить данные гарнитур";break;
        case State::Checking:info=L"Проверяем гарнитуры…";break;
        default:info=L"Опрос отключён";break;
    }
    SetText(HSC_STATUS,pending?L"Нажмите «Применить», чтобы сохранить":!enabled?L"Опрос отключён":info);
    std::wstring details;
    if(!pending&&enabled){
        if(headsetReport.state==State::Missing||headsetReport.state==State::Invalid)
            details=i18n::T(L"Запустите установщик и выберите HeadsetControl.");
        if(headsetReport.state==State::Empty)details=i18n::T(L"Совместимые гарнитуры с данными о заряде не найдены.");
        if(headsetReport.state==State::Ready){
            details=i18n::T(L"Добавлено: ")+std::to_wstring(headsetReport.devices.size())+i18n::T(L" · Уже в программе: ")+std::to_wstring(headsetReport.native);
            for(const auto& device:headsetReport.devices)details+=L" · "+device.name;
        }
    }
    SetText(HSC_COUNT,details);
    EnableWindow(GetDlgItem(window,HSC_TEST),enabled&&!pending&&headsetReport.state!=State::Checking);
}
void UpdateControls(){
    const bool on=Checked(AUTO_UPDATES);
    EnableWindow(GetDlgItem(window,PREVIEW_UPDATES),on);
    bool changed=on!=draft.autoUpdates||(on&&Checked(PREVIEW_UPDATES)!=draft.includePreviews);
    SetText(UPDATE_STATUS,changed?L"Нажмите «Применить», чтобы сохранить":on?updateText:L"Проверка отключена");
    SetText(RELEASE_PAGE,on&&!changed&&!updateTag.empty()?L"Открыть версию":L"Проверить сейчас");
    EnableWindow(GetDlgItem(window,RELEASE_PAGE),!changed);
}
void WeatherControls(){
 if(!weatherApiEdit||!accuEdit)return;
 if((draft.weatherSource==0&&!draft.enableWeatherApi)||(draft.weatherSource==1&&!draft.enableAccu))draft.weatherSource=AppSettings::OpenMeteo;
 SetText(WEATHER_SOURCE,SourceName());
 for(HWND h:{weatherApiEdit,weatherApiLink})ShowWindow(h,page==2&&draft.enableWeatherApi?SW_SHOW:SW_HIDE);
 for(HWND h:{accuEdit,accuLink})ShowWindow(h,page==2&&draft.enableAccu?SW_SHOW:SW_HIDE);
}
void LocationControls(){bool busy=locationJob&&!locationJob->done.load(std::memory_order_acquire);EnableWindow(GetDlgItem(window,CITY),!draft.locationFromSystem&&!busy);EnableWindow(GetDlgItem(window,LOCATION_FIND),!busy);EnableWindow(GetDlgItem(window,LOCATION_MODE),!busy);SetText(LOCATION_FIND,busy?L"Поиск…":draft.locationFromSystem?L"Определить":L"Найти");}
void Page(int n){page=n;for(auto&c:controls)ShowWindow(c.h,c.page<0||c.page==n?SW_SHOW:SW_HIDE);WeatherControls();LocationControls();for(auto&c:controls)InvalidateRect(c.h,nullptr,TRUE);InvalidateRect(window,nullptr,TRUE);}
int savedTransparency=14;
void Scale(){
 draft.cardTransparency=(int)SendDlgItemMessageW(window,CARD_ALPHA,TBM_GETPOS,0,0);
 SetText(CARD_PERCENT,std::to_wstring(draft.cardTransparency)+L"%");
 SetText(700,std::to_wstring((int)SendDlgItemMessageW(window,LOCK_SCALE,TBM_GETPOS,0,0))+L"%");SetText(701,std::to_wstring((int)SendDlgItemMessageW(window,BATTERY,TBM_GETPOS,0,0))+i18n::T(L" мин"));if(preview)InvalidateRect(preview,nullptr,FALSE);}
LRESULT CALLBACK PreviewProc(HWND h,UINT m,WPARAM w,LPARAM l){if(m!=WM_PAINT)return DefWindowProcW(h,m,w,l);PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);LinearGradientBrush bg(Point(0,0),Point(r.right,r.bottom),Color(255,47,78,143),Color(255,17,27,62));g.FillRectangle(&bg,0,0,r.right,r.bottom);SolidBrush haze(Color(22,255,255,255));g.FillEllipse(&haze,(int)-r.right/4,(int)r.bottom/3,(int)r.right,(int)r.bottom*2);
 RECT caption{P(18),P(12),r.right-P(18),P(36)};Write(dc,L"Локскрин · фрагмент",caption,smallFont,RGB(222,229,248));
 if(Checked(LOCK_ON)){auto list=previewItems;list.erase(std::remove_if(list.begin(),list.end(),[](const WidgetItem&i){return i.type==WidgetType::Date?!Checked(SHOW_DATE):i.type==WidgetType::Battery?!Checked(SHOW_BATTERY):i.type==WidgetType::Weather?!Checked(SHOW_WEATHER):false;}),list.end());if(Checked(SHOW_DATE)&&std::none_of(list.begin(),list.end(),[](const WidgetItem&i){return i.type==WidgetType::Date;})){WidgetItem date;date.type=WidgetType::Date;date.text=appdate::Current();list.push_back(date);}if(!list.empty()){int scale=(int)SendDlgItemMessageW(window,LOCK_SCALE,TBM_GETPOS,0,0);auto img=widget::RenderStrip(list,MulDiv(P(144),scale,100),false,appearance::LockscreenColor(draft.taskbarColor));Bitmap b(img.width,img.height,img.width*4,PixelFormat32bppPARGB,(BYTE*)img.pixels.data());float factor=std::min(1.f,(r.right-P(32))/(float)img.width);g.DrawImage(&b,(r.right-img.width*factor)/2,(r.bottom-img.height*factor)/2+P(12),img.width*factor,img.height*factor);}}else{RECT text{0,P(52),r.right,r.bottom-P(14)};Write(dc,L"Виджет выключен",text,font,RGB(222,229,248),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
 EndPaint(h,&ps);return 0;}
void CreateFonts(){
 int dpi=UiDpi();auto make=[&](int size,int weight){return typography::Font(MulDiv(size,dpi,96),weight);};font=make(13,FW_NORMAL);smallFont=make(11,FW_NORMAL);semibold=make(13,FW_MEDIUM);titleFont=make(22,FW_SEMIBOLD);
}
void CreateControls(){
 CreateFonts();
 Button(NAV_GENERAL,L"Виджеты",14,146,172,-1);Button(NAV_LOCK,L"Экран блокировки",14,188,172,-1);Button(NAV_SERVICES,L"Город и сервисы",14,230,172,-1);Button(NAV_HSC,L"Гарнитуры",14,272,172,-1);Button(NAV_ABOUT,L"О программе",14,314,172,-1);
 // Widgets: keep keyboard navigation in the same order as the visible rows.
 Toggle(SHOW_BATTERY,L"Батареи устройств",draft.showBattery,109,0);
 Toggle(SHOW_WEATHER,L"Погода",draft.showWeather,151,0);
 Toggle(AUTOSTART,L"Запускать вместе с Windows",draft.autostart,193,0);
 Label(L"Опрос батарей",232,269,360,0);Add(L"STATIC",L"",SS_RIGHT,701,684,269,92,24,0);HWND battery=Add(TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,BATTERY,224,294,560,26,0);SendMessageW(battery,TBM_SETRANGE,TRUE,MAKELONG(1,60));SendMessageW(battery,TBM_SETPOS,TRUE,draft.batteryMinutes);Label(L"1 минута",232,321,160,0,true);
 HWND batteryMax=Add(L"STATIC",L"1 час",SS_RIGHT,702,684,321,92,24,0);
 SendMessageW(batteryMax,WM_SETFONT,(WPARAM)smallFont,TRUE);
 SetWindowLongPtrW(batteryMax,GWLP_USERDATA,1);
 Label(L"Уведомлять о низком заряде",232,362,300,0);
 Button(WARN_LEVEL,WarningText().c_str(),550,359,226,0);
 Label(L"Цветовая схема окна",232,448,300,0);
 Button(THEME_MODE,draft.themeMode==0?L"Как в системе":draft.themeMode==1?L"Светлая":L"Тёмная",550,445,226,0);
 Label(L"Цвет виджетов",232,503,170,0);
 Palette(false,501,0);Button(TASK_AUTO,L"Авто",704,500,72,0);
 Label(L"Прозрачность подсказки",232,558,216,0);
 HWND alpha=Add(TRACKBAR_CLASSW,L"Прозрачность подсказки",TBS_NOTICKS|WS_TABSTOP,CARD_ALPHA,454,559,270,26,0);
 SendMessageW(alpha,TBM_SETRANGE,TRUE,MAKELONG(0,70));
 SendMessageW(alpha,TBM_SETPOS,TRUE,draft.cardTransparency);
 Add(L"STATIC",L"",SS_RIGHT,CARD_PERCENT,726,558,50,24,0);
 Toggle(LOCK_ON,L"Показывать виджет на локскрине",draft.lockscreenEnabled,122,1);Toggle(SHOW_DATE,L"Показывать дату на экране блокировки",draft.showDate,160,1);
 WNDCLASSW wc{};wc.lpfnWndProc=PreviewProc;wc.hInstance=instance;wc.lpszClassName=L"BattSkyPreview";RegisterClassW(&wc);preview=Add(wc.lpszClassName,L"",0,0,216,208,582,156,1,false);SetWindowRgn(preview,CreateRoundRectRgn(0,0,P(582)+1,P(156)+1,P(24),P(24)),FALSE);
 Label(L"Размер",232,410,320,1);Add(L"STATIC",L"",SS_RIGHT,700,684,410,92,22,1);HWND size=Add(TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP,LOCK_SCALE,226,440,556,30,1);SendMessageW(size,TBM_SETRANGE,TRUE,MAKELONG(50,200));SendMessageW(size,TBM_SETPOS,TRUE,draft.lockscreenScale);Button(RESET_SIZE,L"Сбросить до 100%",232,480,170,1);
 Label(L"Цвет виджетов",236,527,400,1);Button(LOCK_AUTO,L"Авто",704,523,72,1);Palette(true,569,1);

 Label(L"Город",232,120,220,2);Button(LOCATION_MODE,draft.locationFromSystem?L"Геолокация Windows":L"Ввести вручную",500,116,274,2);
 HWND city=Add(L"EDIT",draft.city.c_str(),ES_AUTOHSCROLL|WS_TABSTOP,CITY,244,164,398,24,2);SendMessageW(city,EM_SETCUEBANNER,FALSE,(LPARAM)i18n::T(L"Введите название города").c_str());SendMessageW(city,EM_SETLIMITTEXT,100,0);Button(LOCATION_FIND,draft.locationFromSystem?L"Определить":L"Найти",668,160,108,2);
 HWND locStatus=Add(L"STATIC",draft.locationFromSystem?L"Местоположение Windows":L"Поиск без ключа · Open-Meteo / GeoNames",SS_ENDELLIPSIS,LOCATION_STATUS,216,208,582,18,2,false);SendMessageW(locStatus,WM_SETFONT,(WPARAM)smallFont,TRUE);SetWindowLongPtrW(locStatus,GWLP_USERDATA,1);

 Label(L"Источник погоды",232,248,200,2);Button(WEATHER_SOURCE,SourceName(),488,244,286,2);
 weatherIntervalLabel=Label(L"Интервал обновления погоды",232,288,280,2);weatherIntervalButton=Button(WEATHER_INTERVAL,(std::to_wstring(draft.weatherMinutes)+L" минут").c_str(),548,284,226,2);
 Label(L"Open-Meteo работает без ключа. Включите сервис, чтобы добавить его в список.",232,320,552,2,true);
 Toggle(ENABLE_API,L"WeatherAPI.com",draft.enableWeatherApi,360,2);
 Toggle(ENABLE_ACCU,L"AccuWeather",draft.enableAccu,444,2);
 auto keyField=[](int id,int y,const std::wstring& value){
   HWND edit=Add(L"EDIT",value.c_str(),ES_AUTOHSCROLL|ES_PASSWORD|WS_TABSTOP,id,232,y,350,24,2);
   SendMessageW(edit,EM_SETLIMITTEXT,512,0);SendMessageW(edit,EM_SETCUEBANNER,FALSE,(LPARAM)i18n::T(L"API-ключ").c_str());return edit;
 };
 weatherApiEdit=keyField(WEATHERAPI_KEY,396,draft.weatherApiKey);
 weatherApiLink=Add(WC_LINK,L"<a>Получить API-ключ ↗</a>",WS_TABSTOP,WEATHERAPI_LINK,602,396,174,24,2);
 accuEdit=keyField(ACCU_KEY,480,draft.accuweatherKey);
 accuLink=Add(WC_LINK,L"<a>Получить API-ключ ↗</a>",WS_TABSTOP,ACCU_LINK,602,480,174,24,2);
 Toggle(RAIN_ALERTS,L"Предупреждать об осадках · Open-Meteo",draft.precipitationAlerts,568,2);
 weatherKeysNote=Label(L"При отключении сервиса его ключ остаётся на компьютере под защитой Windows DPAPI.",232,522,548,2,true,38,true);
 Label(L"Язык программы",232,140,240,3);std::wstring languageName=L"Как в системе";for(const auto&lang:i18n::Languages())if(draft.language==lang.code)languageName=lang.name;Button(LANGUAGE,languageName.c_str(),488,136,286,3);
 Label(L"Язык меняется сразу, без перезапуска.",232,176,540,3,true,28);
 Label(L"BattSkyra",232,226,360,3);Label((i18n::T(L"Версия")+L" 0.9.1 RC2").c_str(),232,260,540,3,true);
 Label(L"Автор программы: Александр Гудовшиков (AlexandrEvil)",232,308,540,3);
 Label(L"Исходный код BattSkyra включён в архив исходников.",232,344,540,3,true,28);
 Add(WC_LINK,L"<a>Проект-основа Wedgu · исходный код ↗</a>",WS_TABSTOP,GITHUB_LINK,232,378,540,28,3);
 Label(L"На основе Wireless Device Battery Monitor · GPL-3.0",232,410,540,3,true,24);auto upstream=L"<a>"+i18n::T(L"Оригинальный проект ↗")+L"</a>";Add(WC_LINK,upstream.c_str(),WS_TABSTOP,UPSTREAM_LINK,232,436,540,26,3);
 Toggle(AUTO_UPDATES,L"Проверять обновления на GitHub раз в сутки",draft.autoUpdates,499,3);
 Toggle(PREVIEW_UPDATES,L"Учитывать предварительные версии (Pre-release)",draft.includePreviews,535,3);
 auto statusLabel=Add(L"STATIC",L"",SS_ENDELLIPSIS,UPDATE_STATUS,232,573,375,24,3);
 SendMessageW(statusLabel,WM_SETFONT,(WPARAM)smallFont,TRUE);
 SetWindowLongPtrW(statusLabel,GWLP_USERDATA,1);
 Button(RELEASE_PAGE,L"Проверить сейчас",614,570,162,3);UpdateControls();
 Toggle(HSC_ON,L"Дополнительный опрос гарнитур",draft.headsetControl,126,4);
 Label(L"HeadsetControl 4.4.0 · USB / 2,4 ГГц",232,160,538,4,true);
 Label(L"Состояние",232,232,272,4);
 Button(HSC_TEST,L"Проверить устройства",546,229,230,4);
 Add(L"STATIC",L"",SS_ENDELLIPSIS,HSC_STATUS,232,275,544,24,4);
 auto count=Add(L"STATIC",L"",SS_ENDELLIPSIS,HSC_COUNT,232,306,544,24,4);
 SendMessageW(count,WM_SETFONT,(WPARAM)smallFont,TRUE);SetWindowLongPtrW(count,GWLP_USERDATA,1);
 Label(L"Как это работает",232,385,530,4);
 Label(L"Сначала BattSkyra проверяет встроенные драйверы. HeadsetControl добавляет остальные совместимые гарнитуры, не меняя настройки звука.",232,425,537,4,true,58);
 Label(L"Источник заряда указан в меню «Устройства и отображение».",232,491,540,4,true,36);
 Button(HSC_LINK,L"HeadsetControl на GitHub ↗",232,537,266,4);
 HeadsetControls();
 Button(CANCEL,L"Закрыть",582,620,98,-1);Button(SAVE,L"Применить",694,620,104,-1);Scale();Page(0);
}
void Card(Graphics&g,int x,int y,int w,int h){x=X(x,w);Round(g,RectF((float)P(x),(float)P(y),(float)P(w),(float)P(h)),(float)P(11),C(cardColor));}
void StripPreview(Graphics& g,HDC dc){
    std::vector<WidgetItem> list;
    for(const auto& it:previewItems){
        if(it.type==WidgetType::Battery&&Checked(SHOW_BATTERY))list.push_back(it);
        if(it.type==WidgetType::Weather&&Checked(SHOW_WEATHER))list.push_back(it);
    }
    bool pending=Checked(SHOW_WEATHER)&&std::none_of(list.begin(),list.end(),[](const WidgetItem& i){return i.type==WidgetType::Weather;});
    if(pending){WidgetItem it;it.type=WidgetType::Weather;it.condition=-1;it.text=L"—";list.push_back(it);}
    Card(g,424,24,374,48);
    if(list.empty()){g.Flush();TextAt(dc,L"Нет данных для предпросмотра",428,25,366,46,smallFont,muted,DT_CENTER|DT_SINGLELINE|DT_VCENTER);return;}
    auto strip=widget::RenderStrip(list,UiDpi(),systemLight,draft.taskbarColor);
    if(strip.width<=0||strip.height<=0)return;
    Bitmap image(strip.width,strip.height,strip.width*4,PixelFormat32bppPARGB,(BYTE*)strip.pixels.data());
    float scale=std::min({1.f,float(P(358))/strip.width,float(P(40))/strip.height});
    float width=strip.width*scale,height=strip.height*scale;
    g.DrawImage(&image,RectF(P(X(424,374))+(P(374)-width)/2,P(24)+(P(48)-height)/2,width,height));
}
void Paint(HWND h){PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC mem=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,r.right,r.bottom);auto old=SelectObject(mem,bitmap);HBRUSH background=panelBrush?panelBrush:CreateSolidBrush(panel);FillRect(mem,&r,background);if(!panelBrush)DeleteObject(background);Graphics g(mem);g.SetSmoothingMode(SmoothingModeAntiAlias);SolidBrush side(C(sideColor));g.FillRectangle(&side,P(X(0,200)),0,P(200),r.bottom);Pen divider(C(lineColor));g.DrawLine(&divider,P(i18n::RTL()?622:200),0,P(i18n::RTL()?622:200),r.bottom);
 branding::DrawMark(g,RectF((float)P(X(22,34)),(float)P(26),(float)P(34),(float)P(34)));g.Flush();TextAt(mem,L"BattSkyra",66,24,120,38,titleFont,ink);TextAt(mem,L"Настройки",22,112,160,20,smallFont,muted);
 const wchar_t*titles[]={L"Виджеты",L"Экран блокировки",L"Город и сервисы",L"О программе",L"Гарнитуры"};TextAt(mem,titles[page],216,28,page==0?202:582,34,titleFont,ink);if(page!=0)TextAt(mem,page==1?L"Размер и цвет виджета · исходный фон сохранится.":page==2?L"Местоположение и источники данных.":L"",216,69,582,22,smallFont,muted);
 if(page==0){
    StripPreview(g,mem);
    Card(g,216,100,582,126);
    Card(g,216,260,582,138);
    Card(g,216,432,582,166);
    Pen rule(C(lineColor));
    for(int y:{142,184,350,487,543})g.DrawLine(&rule,P(X(232,544)),P(y),P(X(232,544)+544),P(y));
    g.Flush();
    TextAt(mem,L"Панель задач",216,74,582,22,semibold,muted);
    TextAt(mem,L"Батареи",216,233,582,22,semibold,muted);
    TextAt(mem,L"Оформление",216,405,582,22,semibold,muted);
 }
 if(page==1){Card(g,216,106,582,96);Card(g,216,394,582,218);}
 if(page==2){Card(g,216,106,582,100);Round(g,RectF((float)P(X(232,420)),(float)P(156),(float)P(420),(float)P(40)),(float)P(7),C(fieldColor));Card(g,216,230,582,376);}
 if(page==4){Card(g,216,106,582,96);Card(g,216,214,582,136);Card(g,216,362,582,226);}
 if(page==3){Card(g,216,106,582,364);Card(g,216,480,582,130);}
 TextAt(mem,L"BattSkyra 0.9.1 RC2",20,616,174,24,smallFont,muted);
 std::wstring line=sampling?L"Пипетка: нажмите на цвет · Esc — отмена":currentStatus.empty()?L"Подключаем устройства…":currentStatus;if(page==0&&!sampling&&line!=L"Настройки сохранены"){line=L"";}if(page==4)line=L"HeadsetControl · Sapd · GPL-3.0";if(page==3)line=L"GPL-3.0 · unioneon";if(page==2){auto start=line.find(L"Погода:");if(start!=std::wstring::npos)line=line.substr(start);}else if(page==1){auto start=line.find(L"Локскрин:");if(start!=std::wstring::npos)line=line.substr(start);}auto cut=line.find(L'\n');if(cut!=std::wstring::npos)line.resize(cut);TextAt(mem,line,216,616,350,34,smallFont,muted);
 BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);EndPaint(h,&ps);}
void DrawButton(DRAWITEMSTRUCT*d){HDC dc=d->hDC;RECT r=d->rcItem;int id=d->CtlID;COLORREF base=(id>=NAV_GENERAL&&id<=NAV_HSC)?navColor:(id==CANCEL||id==SAVE)?panel:cardColor;HBRUSH brush=CreateSolidBrush(base);FillRect(dc,&r,brush);DeleteObject(brush);Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);bool down=d->itemState&ODS_SELECTED;bool focus=d->itemState&ODS_FOCUS;auto rect=RectF((float)r.left,(float)r.top,(float)(r.right-r.left),(float)(r.bottom-r.top));
 int swatchIndex=id>=TASK_SWATCH&&id<TASK_SWATCH+6?id-TASK_SWATCH:id>=LOCK_SWATCH&&id<LOCK_SWATCH+6?id-LOCK_SWATCH:-1;
 if(swatchIndex>=0){bool lock=id>=LOCK_SWATCH;COLORREF selected=lock?draft.lockscreenColor:draft.taskbarColor;SolidBrush b(C(presets[swatchIndex]));g.FillEllipse(&b,P(3),P(3),P(22),P(22));Pen border(Color(255,204,207,215),1);g.DrawEllipse(&border,P(3),P(3),P(22),P(22));if(selected==presets[swatchIndex]){Pen ring(C(accent),(float)P(2));g.DrawEllipse(&ring,P(1),P(1),P(26),P(26));}return;}
 if(id==TASK_COLOR||id==LOCK_COLOR){LinearGradientBrush gradient(Point(0,0),Point(P(30),P(30)),Color(255,244,193,214),Color(255,139,210,223));Color colors[]={Color(255,247,215,150),Color(255,237,180,204),Color(255,164,176,239),Color(255,141,220,208)};REAL stops[]={0,.33f,.66f,1};gradient.SetInterpolationColors(colors,stops,4);g.FillEllipse(&gradient,P(3),P(3),P(24),P(24));Pen plus(Color(255,255,255,255),(float)P(1));g.DrawLine(&plus,P(10),P(15),P(20),P(15));g.DrawLine(&plus,P(15),P(10),P(15),P(20));return;}
 if(id==TASK_PICK||id==LOCK_PICK){Pen pen(C(ink),1.4f*P(1));pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);g.DrawLine(&pen,P(11),P(21),P(21),P(11));g.DrawLine(&pen,P(9),P(18),P(14),P(23));g.DrawLine(&pen,P(17),P(9),P(23),P(15));g.DrawLine(&pen,P(9),P(22),P(7),P(24));g.DrawLine(&pen,P(20),P(9),P(22),P(7));return;}
 if(checks.count(id)){
   bool on=checks[id];float inset=(float)P(2);RectF track(rect.X+inset,rect.Y+inset,rect.Width-2*inset,rect.Height-2*inset);
   Round(g,track,track.Height/2,on?C(accent):C(muted));
   float margin=(float)P(3),diameter=track.Height-2*margin;float x=on?track.GetRight()-margin-diameter:track.X+margin;
   SolidBrush knob(Color(255,255,255,255));g.FillEllipse(&knob,x,track.Y+margin,diameter,diameter);
   if(focus&&!(d->itemState&ODS_NOFOCUSRECT)){RECT ring=r;InflateRect(&ring,-P(1),-P(1));DrawFocusRect(dc,&ring);}return;
 }

 bool nav=id>=NAV_GENERAL&&id<=NAV_HSC,selected=nav&&page==id-NAV_GENERAL,primary=id==SAVE;bool automatic=(id==TASK_AUTO||id==LOCK_AUTO)&&draft.taskbarColor==CLR_INVALID;
 COLORREF bg=nav?(selected?navSelected:navColor):primary?accent:controlColor;if(automatic)bg=systemLight?RGB(229,239,252):RGB(38,66,89);if(down)bg=primary?RGB(0,101,218):RGB(215,218,226);Round(g,rect,(float)P(7),C(bg));wchar_t text[120]{};GetWindowTextW(d->hwndItem,text,120);RECT tr=r;if(nav||id==WEATHER_SOURCE||id==WEATHER_INTERVAL||id==WARN_LEVEL||id==LOCATION_MODE||id==LANGUAGE||id==THEME_MODE){int arrowPadding=(id==WEATHER_SOURCE||id==WEATHER_INTERVAL||id==WARN_LEVEL||id==LOCATION_MODE||id==LANGUAGE||id==THEME_MODE)?34:12;tr.left+=P(i18n::RTL()?arrowPadding:12);tr.right-=P(i18n::RTL()?12:arrowPadding);}Write(dc,text,tr,selected||primary?semibold:font,(d->itemState&ODS_DISABLED)?RGB(150,153,163):primary?RGB(255,255,255):automatic?(systemLight?accent:RGB(140,207,255)):ink,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|((nav||id==WEATHER_SOURCE)?DT_LEFT:DT_CENTER));if(id==WEATHER_SOURCE||id==WEATHER_INTERVAL||id==WARN_LEVEL||id==LOCATION_MODE||id==LANGUAGE||id==THEME_MODE){Pen arrow(C(muted),1.3f);float x=(float)(i18n::RTL()?P(18):r.right-P(18)),y=(float)(r.top+P(13));g.DrawLine(&arrow,x-P(3),y,x,y+P(3));g.DrawLine(&arrow,x,y+P(3),x+P(3),y);}if(focus&&!(d->itemState&ODS_NOFOCUSRECT)){RECT ring=r;InflateRect(&ring,-P(4),-P(4));DrawFocusRect(dc,&ring);}}
void RedrawColors(){if(window)InvalidateRect(window,nullptr,FALSE);for(auto&c:controls){int id=GetDlgCtrlID(c.h);if((id>=TASK_SWATCH&&id<LOCK_SWATCH+6)||id==TASK_AUTO||id==LOCK_AUTO)InvalidateRect(c.h,nullptr,FALSE);}InvalidateRect(preview,nullptr,FALSE);}
void SetColor(bool,COLORREF color){std::wstring error;if(!settings::SaveColors(color,error)){i18n::Message(window,error.c_str(),L"Цвет",MB_ICONERROR);return;}draft.taskbarColor=color;draft.lockscreenColor=color;RedrawColors();SendMessageW(owner,settingsui::ColorsChanged,(WPARAM)color,0);}
void ChooseColor(bool lock){colorpicker::Show(instance,window,COLOR_CHOSEN,COLOR_SAMPLE,lock?1:0,lock?draft.lockscreenColor:draft.taskbarColor);}
void Sample(bool lock){colorpicker::Close();sampleTarget=lock?1:0;sampling=true;SetCapture(window);SetCursor(LoadCursorW(nullptr,IDC_CROSS));InvalidateRect(window,nullptr,FALSE);}
COLORREF ScreenPixel(){POINT p;GetCursorPos(&p);HDC screen=GetDC(nullptr);COLORREF color=GetPixel(screen,p.x,p.y);ReleaseDC(nullptr,screen);return color;}

bool Save();
void StartLookup(){
 if(locationJob&&!locationJob->done.load(std::memory_order_acquire))return;
 draft.weatherApiKey=Text(WEATHERAPI_KEY);draft.accuweatherKey=Text(ACCU_KEY);auto query=Text(CITY);if(!draft.locationFromSystem&&query.size()<2){SetText(LOCATION_STATUS,L"Введите название города (не менее 2 букв).");pendingSave=false;return;}
 locationReady=false;cityMatches.clear();locationJob=location::Start(query,draft.locationFromSystem,L"",AppSettings::OpenMeteo);LocationControls();SetText(LOCATION_STATUS,draft.locationFromSystem?L"Определяем местоположение через Windows…":L"Ищем город…");SetTimer(window,LOCATION_TIMER,100,nullptr);
}
void ChoosePlace(const environment::Place& place){draft.city=place.name;draft.latitude=place.latitude;draft.longitude=place.longitude;resolvedCity=place.name;SetText(CITY,place.name);locationReady=true;SetText(LOCATION_STATUS,place.detail.empty()?place.name:place.name+L" · "+place.detail);LocationControls();bool save=pendingSave;pendingSave=false;if(save)Save();}
void FinishLookup(){
 if(!locationJob||!locationJob->done.load(std::memory_order_acquire))return;
 KillTimer(window,LOCATION_TIMER);auto result=locationJob;locationJob.reset();LocationControls();
 if(!result->error.empty()){SetText(LOCATION_STATUS,result->error);pendingSave=false;return;}
 cityMatches=result->places;if(cityMatches.empty()){SetText(LOCATION_STATUS,L"Город не найден. Уточните название.");pendingSave=false;return;}
 if(cityMatches.size()==1){ChoosePlace(cityMatches.front());return;}
 SetText(LOCATION_STATUS,L"Выберите подходящий город из списка.");std::vector<popup::Row> rows;for(size_t i=0;i<cityMatches.size();++i)rows.push_back({LOCATION_FIRST+(UINT)i,cityMatches[i].name,cityMatches[i].detail});popup::ShowAnchored(instance,window,GetDlgItem(window,CITY),L"Выберите город",rows);
}
bool Save(){
 draft.headsetControl=Checked(HSC_ON);draft.autoUpdates=Checked(AUTO_UPDATES);draft.includePreviews=Checked(PREVIEW_UPDATES);draft.precipitationAlerts=Checked(RAIN_ALERTS);
 if(!draft.locationFromSystem&&Text(CITY).empty()){resolvedCity.clear();draft.latitude=draft.longitude=0;locationReady=true;}
 if(!locationReady||(!draft.locationFromSystem&&_wcsicmp(Text(CITY).c_str(),resolvedCity.c_str())!=0)){pendingSave=true;StartLookup();return false;}
 draft.city=resolvedCity;draft.showDate=Checked(SHOW_DATE);draft.autostart=Checked(AUTOSTART);
draft.weatherApiKey=Text(WEATHERAPI_KEY);draft.accuweatherKey=Text(ACCU_KEY);draft.batteryMinutes=(int)SendDlgItemMessageW(window,BATTERY,TBM_GETPOS,0,0);draft.lockscreenScale=(int)SendDlgItemMessageW(window,LOCK_SCALE,TBM_GETPOS,0,0);draft.showBattery=Checked(SHOW_BATTERY);draft.showWeather=Checked(SHOW_WEATHER);draft.lockscreenEnabled=Checked(LOCK_ON);
 if(draft.weatherSource!=draft.ActiveSource()){Page(2);i18n::Message(window,L"Введите ключ выбранного сервиса или выберите Open-Meteo.",L"Погода",MB_ICONWARNING);return false;}
 std::wstring error;if(!settings::Save(draft,error)){i18n::Message(window,error.c_str(),L"Настройки",MB_ICONWARNING);return false;}savedTransparency=draft.cardTransparency;HeadsetControls();PostMessageW(owner,applied,0,0);return true;}
void ChangeLanguage(const std::wstring& language){
 std::wstring error;if(!settings::SaveLanguage(language,error)){i18n::Message(window,error,L"Язык программы",MB_ICONERROR);return;}
 // Snapshot edits without saving them. Language is the only immediately persisted preference.
 auto city=Text(CITY);draft.weatherApiKey=Text(WEATHERAPI_KEY);draft.accuweatherKey=Text(ACCU_KEY);draft.batteryMinutes=(int)SendDlgItemMessageW(window,BATTERY,TBM_GETPOS,0,0);draft.lockscreenScale=(int)SendDlgItemMessageW(window,LOCK_SCALE,TBM_GETPOS,0,0);draft.showBattery=Checked(SHOW_BATTERY);draft.showWeather=Checked(SHOW_WEATHER);draft.showDate=Checked(SHOW_DATE);draft.autostart=Checked(AUTOSTART);draft.lockscreenEnabled=Checked(LOCK_ON);draft.language=language;draft.headsetControl=Checked(HSC_ON);draft.autoUpdates=Checked(AUTO_UPDATES);draft.includePreviews=Checked(PREVIEW_UPDATES);draft.precipitationAlerts=Checked(RAIN_ALERTS);
 KillTimer(window,LOCATION_TIMER);locationJob.reset();cityMatches.clear();pendingSave=false;colorpicker::Close();sampling=false;if(GetCapture()==window)ReleaseCapture();
 for(auto&control:controls){DestroyWindow(control.h);}controls.clear();checks.clear();preview=nullptr;DeleteObject(font);DeleteObject(smallFont);DeleteObject(titleFont);DeleteObject(semibold);
 i18n::Configure(language);SetWindowTextW(window,i18n::T(L"BattSkyra — Настройки").c_str());CreateControls();SetText(CITY,city);Page(3);SendMessageW(owner,settingsui::LanguageChanged,0,0);
}
void FitSettings(HWND h,int dpi,RECT area,int left,int top){
    static bool fitting=false;
    if(fitting)return;
    fitting=true;
    auto fit=bounds::Settings(dpi,area.right-area.left,area.bottom-area.top,(DWORD)GetWindowLongPtrW(h,GWL_STYLE));
    int x=std::clamp<int>(left,area.left,std::max<LONG>(area.left,area.right-fit.width));
    int y=std::clamp<int>(top,area.top,std::max<LONG>(area.top,area.bottom-fit.height));
    int oldDpi=UiDpi();layoutDpi=fit.dpi;
    SetWindowPos(h,nullptr,x,y,fit.width,fit.height,SWP_NOZORDER|SWP_NOACTIVATE);
    if(oldDpi!=layoutDpi){
        HFONT f=font,sm=smallFont,tl=titleFont,sb=semibold;CreateFonts();
        for(const auto& c:controls){
            HFONT old=(HFONT)SendMessageW(c.h,WM_GETFONT,0,0);
            SendMessageW(c.h,WM_SETFONT,(WPARAM)(old==sm?smallFont:old==sb?semibold:old==tl?titleFont:font),FALSE);
            MoveWindow(c.h,P(X(c.x,c.w)),P(c.y),P(c.w),P(c.height),FALSE);
        }
        if(preview)SetWindowRgn(preview,CreateRoundRectRgn(0,0,P(582)+1,P(156)+1,P(24),P(24)),FALSE);
        for(auto obj:{f,sm,tl,sb})DeleteObject(obj);
    }
    RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    fitting=false;
}
LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){
 case WM_DPICHANGED:case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:{
    if(!window||controls.empty()||(m==WM_SETTINGCHANGE&&w!=SPI_SETWORKAREA))break;
    RECT rc{};GetWindowRect(h,&rc);if(m==WM_DPICHANGED)rc=*(RECT*)l;
    MONITORINFO mi{sizeof(mi)};
    if(GetMonitorInfoW(MonitorFromRect(&rc,MONITOR_DEFAULTTONEAREST),&mi))
        FitSettings(h,m==WM_DPICHANGED?LOWORD(w):GetDpiForWindow(h),mi.rcWork,rc.left,rc.top);
    return 0;
 }
 case WM_CREATE:window=h;layoutDpi=GetDpiForWindow(h);CreateControls();return 0;
 case COLOR_CHOSEN:SetColor(w!=0,(COLORREF)l);return 0;
 case COLOR_SAMPLE:Sample(w!=0);return 0;
 case WM_SETCURSOR:if(sampling){SetCursor(LoadCursorW(nullptr,IDC_CROSS));return TRUE;}break;
 case WM_MOUSEMOVE:if(sampling){sampleColor=ScreenPixel();SetCursor(LoadCursorW(nullptr,IDC_CROSS));return 0;}break;
 case WM_LBUTTONDOWN:if(sampling)return 0;break;
 case WM_LBUTTONUP:if(sampling){sampleColor=ScreenPixel();sampling=false;ReleaseCapture();if(sampleColor!=CLR_INVALID)SetColor(sampleTarget!=0,sampleColor);InvalidateRect(h,nullptr,FALSE);return 0;}break;
 case WM_CAPTURECHANGED:if(sampling){sampling=false;InvalidateRect(h,nullptr,FALSE);}return 0;
 case WM_PAINT:Paint(h);return 0;case WM_ERASEBKGND:return 1;
 case WM_DRAWITEM:DrawButton((DRAWITEMSTRUCT*)l);return TRUE;
 case WM_HSCROLL:Scale();
    if((HWND)l==GetDlgItem(h,CARD_ALPHA))widget::SetCardTransparency(draft.cardTransparency);
    return 0;
 case WM_TIMER:if(w==LOCATION_TIMER){FinishLookup();return 0;}break;
 case WM_NOTIFY:{auto*n=(NMHDR*)l;

if((n->code==NM_CLICK||n->code==NM_RETURN)&&(n->idFrom==GITHUB_LINK||n->idFrom==UPSTREAM_LINK)){ShellExecuteW(h,L"open",n->idFrom==GITHUB_LINK?L"https://github.com/unioneon/Wedgu":L"https://github.com/krisgfx9/Wireless-Device-Battery-Monitor",nullptr,nullptr,SW_SHOWNORMAL);return 0;}
if((n->code==NM_CLICK||n->code==NM_RETURN)&&(n->idFrom==WEATHERAPI_LINK||n->idFrom==ACCU_LINK)){ShellExecuteW(h,L"open",n->idFrom==WEATHERAPI_LINK?providers::WeatherAPIKeys:providers::AccuWeatherKeys,nullptr,nullptr,SW_SHOWNORMAL);}
 return 0;}
 case WM_COMMAND:{int id=LOWORD(w);if(id==HSC_TEST){SendMessageW(owner,settingsui::CheckHeadsets,0,0);return 0;}
 if(id==HSC_LINK){ShellExecuteW(h,L"open",L"https://github.com/Sapd/HeadsetControl#supported-devices",nullptr,nullptr,SW_SHOWNORMAL);return 0;}
 if(id==THEME_MODE){popup::ShowAnchored(instance,h,GetDlgItem(h,THEME_MODE),L"Цветовая схема окна",{{THEME_SYSTEM,L"Как в системе",L"Следовать теме Windows",false,draft.themeMode==0},{THEME_LIGHT,L"Светлая",L"Всегда использовать светлую тему",false,draft.themeMode==1},{THEME_DARK,L"Тёмная",L"Всегда использовать тёмную тему",false,draft.themeMode==2}});return 0;}if(id==THEME_SYSTEM||id==THEME_LIGHT||id==THEME_DARK){draft.themeMode=id==THEME_SYSTEM?0:id==THEME_LIGHT?1:2;std::wstring error;if(!settings::SaveThemeMode(draft.themeMode,error)){i18n::Message(h,error.c_str(),L"Цветовая схема",MB_ICONERROR);return 0;}settingsui::SetSystemTheme(windowsLight);SetText(THEME_MODE,draft.themeMode==0?L"Как в системе":draft.themeMode==1?L"Светлая":L"Тёмная");InvalidateRect(h,nullptr,TRUE);return 0;}if(id==LANGUAGE){std::vector<popup::Row> rows;auto& langs=i18n::Languages();for(size_t i=0;i<langs.size();++i)rows.push_back({LANGUAGE_FIRST+(UINT)i,langs[i].name,L"",false,draft.language==langs[i].code});popup::ShowAnchored(instance,h,GetDlgItem(h,LANGUAGE),L"Язык программы",rows);return 0;}if(id>=LANGUAGE_FIRST&&id<LANGUAGE_FIRST+(int)i18n::Languages().size()){ChangeLanguage(i18n::Languages()[id-LANGUAGE_FIRST].code);return 0;}if(id==CITY&&HIWORD(w)==EN_CHANGE){locationReady=_wcsicmp(Text(CITY).c_str(),resolvedCity.c_str())==0;return 0;}if(id==LOCATION_FIND){pendingSave=false;StartLookup();return 0;}if(id==LOCATION_MODE){popup::ShowAnchored(instance,h,GetDlgItem(h,LOCATION_MODE),L"Местоположение",{{LOCATION_MANUAL,L"Ввести город вручную",L"Поиск по названию",false,!draft.locationFromSystem},{LOCATION_AUTO,L"Геолокация Windows",L"По данным системы",false,draft.locationFromSystem}});return 0;}if(id==LOCATION_MANUAL||id==LOCATION_AUTO){draft.locationFromSystem=id==LOCATION_AUTO;SetText(LOCATION_MODE,draft.locationFromSystem?L"Геолокация Windows":L"Ввести вручную");locationReady=!draft.locationFromSystem&&_wcsicmp(Text(CITY).c_str(),resolvedCity.c_str())==0;LocationControls();InvalidateRect(GetDlgItem(h,LOCATION_MODE),nullptr,FALSE);pendingSave=false;if(draft.locationFromSystem)StartLookup();return 0;}if(id>=LOCATION_FIRST&&id<LOCATION_FIRST+(int)cityMatches.size()){ChoosePlace(cityMatches[id-LOCATION_FIRST]);return 0;}if(id>=TASK_SWATCH&&id<TASK_SWATCH+6){SetColor(false,presets[id-TASK_SWATCH]);return 0;}if(id>=LOCK_SWATCH&&id<LOCK_SWATCH+6){SetColor(true,presets[id-LOCK_SWATCH]);return 0;}if(id==WEATHER_SOURCE){
   std::vector<popup::Row> rows={{METEO_SOURCE,L"Open-Meteo",L"Без API-ключа",false,draft.weatherSource==2}};
   if(draft.enableWeatherApi)rows.push_back({WEATHER_OPEN,L"WeatherAPI.com",L"",false,draft.weatherSource==0});
   if(draft.enableAccu)rows.push_back({WEATHER_ACCU,L"AccuWeather",L"",false,draft.weatherSource==1});
   popup::ShowAnchored(instance,h,GetDlgItem(h,WEATHER_SOURCE),L"Источник погоды",rows);return 0;
 }
 if(id==METEO_SOURCE||id==WEATHER_OPEN||id==WEATHER_ACCU){
   draft.weatherSource=id==METEO_SOURCE?2:id==WEATHER_OPEN?0:1;WeatherControls();InvalidateRect(GetDlgItem(h,WEATHER_SOURCE),nullptr,FALSE);return 0;
 }
 if(id==RELEASE_PAGE){
    bool current=Checked(AUTO_UPDATES)&&draft.autoUpdates&&Checked(PREVIEW_UPDATES)==draft.includePreviews;
    PostMessageW(owner,current&&!updateTag.empty()?updater::Open:updater::CheckNow,0,0);return 0;
 }
 if(id==WARN_LEVEL){
    std::vector<popup::Row> rows;
    for(unsigned i=0;i<=6;i++)rows.push_back({WARN_FIRST+i,i?std::to_wstring(i*5)+L"%":L"Выключено",L"",false,draft.warningPercent==(int)i*5});
    popup::ShowAnchored(instance,h,GetDlgItem(h,WARN_LEVEL),L"Низкий заряд",rows);return 0;
 }
 if(id>=WARN_FIRST&&id<=WARN_FIRST+6){draft.warningPercent=(id-WARN_FIRST)*5;SetText(WARN_LEVEL,WarningText());return 0;}
 if(id==WEATHER_INTERVAL){std::vector<popup::Row> rows={{WEATHER_5,L"5 минут",L"",false,draft.weatherMinutes==5},{WEATHER_15,L"15 минут",L"",false,draft.weatherMinutes==15},{WEATHER_30,L"30 минут",L"",false,draft.weatherMinutes==30},{WEATHER_60,L"60 минут",L"",false,draft.weatherMinutes==60}};popup::ShowAnchored(instance,h,GetDlgItem(h,WEATHER_INTERVAL),L"Интервал погоды",rows);return 0;}if(id==WEATHER_5||id==WEATHER_15||id==WEATHER_30||id==WEATHER_60){draft.weatherMinutes=id==WEATHER_5?5:id==WEATHER_15?15:id==WEATHER_30?30:60;SetText(WEATHER_INTERVAL,std::to_wstring(draft.weatherMinutes)+L" минут");return 0;}if(id>=NAV_GENERAL&&id<=NAV_HSC){Page(id-NAV_GENERAL);return 0;}if(checks.count(id)){bool enabled=!checks[id];if(id==SHOW_DATE){std::wstring error;if(!settings::SaveDate(enabled,error)){i18n::Message(h,error.c_str(),L"Дата",MB_ICONERROR);return 0;}draft.showDate=enabled;}checks[id]=enabled;if(id==HSC_ON)HeadsetControls();if(id==AUTO_UPDATES||id==PREVIEW_UPDATES)UpdateControls();if(id==SHOW_BATTERY||id==SHOW_WEATHER)InvalidateRect(h,nullptr,FALSE);
 if(id==ENABLE_API||id==ENABLE_ACCU){draft.enableWeatherApi=Checked(ENABLE_API);draft.enableAccu=Checked(ENABLE_ACCU);WeatherControls();InvalidateRect(h,nullptr,TRUE);}
 InvalidateRect((HWND)l,nullptr,FALSE);InvalidateRect(preview,nullptr,FALSE);if(id==SHOW_DATE)SendMessageW(owner,settingsui::DateChanged,enabled?1:0,0);return 0;}switch(id){case CANCEL:DestroyWindow(h);return 0;case SAVE:if(Save()){currentStatus=L"Настройки сохранены";InvalidateRect(h,nullptr,FALSE);}return 0;case RESET_SIZE:SendDlgItemMessageW(h,LOCK_SCALE,TBM_SETPOS,TRUE,100);Scale();return 0;case TASK_COLOR:ChooseColor(false);return 0;case LOCK_COLOR:ChooseColor(true);return 0;case TASK_AUTO:SetColor(false,CLR_INVALID);return 0;case LOCK_AUTO:SetColor(true,CLR_INVALID);return 0;case TASK_PICK:Sample(false);return 0;case LOCK_PICK:Sample(true);return 0;}break;}
 case WM_CTLCOLOREDIT:if(GetDlgCtrlID((HWND)l)==WEATHERAPI_KEY||GetDlgCtrlID((HWND)l)==ACCU_KEY||GetDlgCtrlID((HWND)l)==CITY){SetBkColor((HDC)w,fieldColor);SetTextColor((HDC)w,ink);return (LRESULT)fieldBrush;}[[fallthrough]];
 case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:{if(GetDlgCtrlID((HWND)l)==CITY){SetBkColor((HDC)w,fieldColor);SetTextColor((HDC)w,muted);return (LRESULT)fieldBrush;}bool surface=true;for(auto&c:controls)if(c.h==(HWND)l){surface=c.surface;break;}SetBkColor((HDC)w,surface?cardColor:panel);SetTextColor((HDC)w,GetWindowLongPtrW((HWND)l,GWLP_USERDATA)?muted:ink);return (LRESULT)(surface?cardBrush:panelBrush);}
 case WM_CLOSE:DestroyWindow(h);return 0;
 case WM_DESTROY:widget::SetCardTransparency(savedTransparency);KillTimer(h,LOCATION_TIMER);locationJob.reset();cityMatches.clear();colorpicker::Close();sampling=false;if(GetCapture()==h)ReleaseCapture();controls.clear();checks.clear();window=nullptr;if(panelBrush){DeleteObject(panelBrush);panelBrush=nullptr;}if(cardBrush){DeleteObject(cardBrush);cardBrush=nullptr;}if(fieldBrush){DeleteObject(fieldBrush);fieldBrush=nullptr;}DeleteObject(font);DeleteObject(smallFont);DeleteObject(titleFont);DeleteObject(semibold);return 0;
 }return DefWindowProcW(h,m,w,l);}
}
namespace settingsui {
void HeadsetStatus(const hsc::Report& report){headsetReport=report;HeadsetControls();}
void ReleaseStatus(const std::wstring& text,const std::wstring& tag){
    updateText=text;updateTag=tag;
    if(window&&GetDlgItem(window,UPDATE_STATUS))UpdateControls();
}
void SetSystemTheme(bool light){windowsLight=light;if(!window)draft=settings::Load();bool effective=draft.themeMode==0?windowsLight:draft.themeMode==1;systemLight=effective;light=effective;panel=light?RGB(248,248,250):RGB(32,32,32);ink=light?RGB(39,41,47):RGB(238,238,242);muted=light?RGB(126,128,137):RGB(166,168,176);accent=RGB(0,122,204);cardColor=light?RGB(255,255,255):RGB(45,45,48);sideColor=light?RGB(242,243,246):RGB(26,26,28);lineColor=light?RGB(232,233,238):RGB(61,61,65);fieldColor=light?RGB(245,245,248):RGB(55,55,59);navColor=light?RGB(242,243,246):RGB(42,42,45);navSelected=light?RGB(225,227,234):RGB(62,62,68);controlColor=light?RGB(230,230,235):RGB(58,58,63);if(panelBrush)DeleteObject(panelBrush);if(cardBrush)DeleteObject(cardBrush);if(fieldBrush)DeleteObject(fieldBrush);panelBrush=CreateSolidBrush(panel);cardBrush=CreateSolidBrush(cardColor);fieldBrush=CreateSolidBrush(fieldColor);if(window){COLORREF caption=panel;DwmSetWindowAttribute(window,35,&caption,sizeof(caption));InvalidateRect(window,nullptr,TRUE);}for(auto&c:controls)InvalidateRect(c.h,nullptr,TRUE);}
void Show(HINSTANCE inst,HWND parent,UINT msg,const std::vector<WidgetItem>&items,const std::wstring&status){if(window){ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);return;}instance=inst;owner=parent;applied=msg;draft=settings::Load();savedTransparency=draft.cardTransparency;SetSystemTheme(windowsLight);resolvedCity=draft.city;locationReady=true;pendingSave=false;locationJob.reset();previewItems=items;currentStatus=status;INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_WIN95_CLASSES|ICC_LINK_CLASS};InitCommonControlsEx(&ic);WNDCLASSW wc{};wc.lpfnWndProc=Proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"BattSkySettings";wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));RegisterClassW(&wc);UINT dpi=GetDpiForSystem();RECT r{0,0,MulDiv(822,dpi,96),MulDiv(670,dpi,96)};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;AdjustWindowRectExForDpi(&r,style,FALSE,0,dpi);MONITORINFO mi{sizeof(mi)};POINT cursor;GetCursorPos(&cursor);GetMonitorInfoW(MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST),&mi);HWND h=CreateWindowExW(0,wc.lpszClassName,i18n::T(L"BattSkyra — Настройки").c_str(),style,mi.rcWork.left+(mi.rcWork.right-mi.rcWork.left-r.right+r.left)/2,mi.rcWork.top+std::max(0L,(mi.rcWork.bottom-mi.rcWork.top-r.bottom+r.top)/2),r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);if(h){
    int dpiHere=GetDpiForWindow(h);auto area=mi.rcWork;
    auto fit=bounds::Settings(dpiHere,area.right-area.left,area.bottom-area.top,style);
    FitSettings(h,dpiHere,area,area.left+(area.right-area.left-fit.width)/2,area.top+(area.bottom-area.top-fit.height)/2);
    if(draft.city.empty()&&draft.showWeather)Page(2);
    int round=2;DwmSetWindowAttribute(h,33,&round,sizeof(round));COLORREF caption=panel;DwmSetWindowAttribute(h,35,&caption,sizeof(caption));ShowWindow(h,SW_SHOW);SetForegroundWindow(h);}}
void Update(const std::vector<WidgetItem>&items,const std::wstring&status){previewItems=items;currentStatus=status;if(window){InvalidateRect(preview,nullptr,FALSE);InvalidateRect(window,nullptr,FALSE);}}
void Close(){if(window)DestroyWindow(window);}
bool Translate(MSG*m){if(window&&m->message==WM_KEYDOWN&&m->wParam==VK_RETURN&&GetFocus()==GetDlgItem(window,CITY)){pendingSave=false;StartLookup();return true;}if(colorpicker::Translate(m))return true;if(window&&sampling&&m->message==WM_KEYDOWN&&m->wParam==VK_ESCAPE){sampling=false;ReleaseCapture();InvalidateRect(window,nullptr,FALSE);return true;}return window&&IsDialogMessageW(window,m);}
}

namespace {
struct MenuData {
 HWND parent;
 std::wstring caption;
 std::vector<popup::Row> rows;
 HFONT font,small;
 int hot=-1,first=0,visible=0;
};
LRESULT CALLBACK MenuProc(HWND h,UINT message,WPARAM w,LPARAM l){
 auto* data=(MenuData*)GetWindowLongPtrW(h,GWLP_USERDATA);
 if(message==WM_NCCREATE){data=(MenuData*)((CREATESTRUCTW*)l)->lpCreateParams;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)data);}
 if(!data)return DefWindowProcW(h,message,w,l);
 int dpi=GetDpiForWindow(h);auto px=[&](int v){return MulDiv(v,dpi,96);};
 auto choose=[&](){if(data->hot<0||data->hot>=(int)data->rows.size())return;auto row=data->rows[data->hot];if(!row.command)return;HWND parent=data->parent;if(!row.stayOpen)DestroyWindow(h);PostMessageW(parent,WM_COMMAND,row.command,0);};
 switch(message){
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC buffer=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,r.right,r.bottom);auto old=SelectObject(buffer,bitmap);HBRUSH sliderBg=CreateSolidBrush(cardColor);FillRect(buffer,&r,sliderBg);DeleteObject(sliderBg);
  {Graphics g(buffer);g.SetSmoothingMode(SmoothingModeAntiAlias);
   RECT header{px(18),px(10),r.right-px(18),px(50)};Write(buffer,data->caption,header,data->small,muted);
   for(int i=data->first;i<std::min((int)data->rows.size(),data->first+data->visible);++i){const auto& row=data->rows[i];int shown=i-data->first;RECT bounds{px(7),px(56+shown*44),r.right-px(7),px(100+shown*44)};
    if((int)i==data->hot&&row.command)Round(g,RectF((float)bounds.left,(float)bounds.top,(float)(bounds.right-bounds.left),(float)(bounds.bottom-bounds.top)),(float)px(8),Color(255,GetRValue(navSelected),GetGValue(navSelected),GetBValue(navSelected)));
    g.Flush();RECT text=bounds;text.left=px(i18n::RTL()?40:18);text.right-=px(i18n::RTL()?18:32);
    if(row.detail.empty())Write(buffer,row.title,text,data->font,row.command?ink:muted);
    else{RECT title=text;title.top+=px(3);title.bottom=title.top+px(21);Write(buffer,row.title,title,data->font,ink);RECT detail=text;detail.top+=px(24);detail.bottom-=px(3);Write(buffer,row.detail,detail,data->small,muted);}
    if(row.checked){RECT check{i18n::RTL()?px(14):r.right-px(34),bounds.top,i18n::RTL()?px(34):r.right-px(14),bounds.bottom};Write(buffer,L"✓",check,data->font,accent,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
   }
  }
  BitBlt(dc,0,0,r.right,r.bottom,buffer,0,0,SRCCOPY);SelectObject(buffer,old);DeleteObject(bitmap);DeleteDC(buffer);EndPaint(h,&ps);return 0;
 }
 case WM_ERASEBKGND:return 1;
 case WM_MOUSEMOVE:{int y=(short)HIWORD(l),index=y<px(56)?-1:(y-px(56))/px(44);if(index>=data->visible)index=-1;if(index>=0)index+=data->first;if(index!=data->hot){data->hot=index;InvalidateRect(h,nullptr,FALSE);}return 0;}
 case WM_MOUSEWHEEL:data->first=std::clamp(data->first-(short)HIWORD(w)/WHEEL_DELTA*3,0,std::max(0,(int)data->rows.size()-data->visible));data->hot=-1;InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_LBUTTONUP:choose();return 0;
 case WM_KEYDOWN:
  if(w==VK_ESCAPE){DestroyWindow(h);return 0;}if(w==VK_RETURN){choose();return 0;}
  if((w==VK_DOWN||w==VK_UP)&&!data->rows.empty()){int size=(int)data->rows.size();for(int i=0;i<size;++i){data->hot=(data->hot+(w==VK_DOWN?1:size-1)+size)%size;if(data->rows[data->hot].command)break;}if(data->hot<data->first)data->first=data->hot;if(data->hot>=data->first+data->visible)data->first=data->hot-data->visible+1;InvalidateRect(h,nullptr,FALSE);}return 0;
 case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE)DestroyWindow(h);return 0;
 case WM_NCDESTROY:DeleteObject(data->font);DeleteObject(data->small);delete data;return 0;
 }
 return DefWindowProcW(h,message,w,l);
}
}
namespace popup {
void ShowAt(HINSTANCE inst,HWND parent,HWND anchor,const std::wstring& caption,const std::vector<Row>& rows){
 WNDCLASSW wc{};wc.lpfnWndProc=MenuProc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"BattSkyMenu";RegisterClassW(&wc);
 POINT point;GetCursorPos(&point);MONITORINFO monitor{sizeof(monitor)};GetMonitorInfoW(MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST),&monitor);
 int dpi=GetDpiForWindow(parent);if(!dpi)dpi=GetDpiForSystem();auto px=[&](int n){return MulDiv(n,dpi,96);};
 HWND existing=FindWindowW(wc.lpszClassName,nullptr);if(existing&&GetWindow(existing,GW_OWNER)!=parent)existing=nullptr;
 RECT box{};if(anchor)GetWindowRect(anchor,&box);else if(existing)GetWindowRect(existing,&box);
 int visible=std::max(1,std::min((int)rows.size(),(int)(monitor.rcWork.bottom-monitor.rcWork.top-px(90))/px(44)));int width=anchor?std::max((int)(box.right-box.left),px(280)):px(360),height=px(66+visible*44);
 int x=anchor?box.left:existing?box.left:point.x-width;
 int y=anchor?box.bottom+px(6):existing?box.bottom-height:point.y-height;
 if(anchor&&y+height>monitor.rcWork.bottom)y=box.top-px(6)-height;
 x=std::clamp(x,(int)monitor.rcWork.left,(int)std::max(monitor.rcWork.left,monitor.rcWork.right-width));y=std::clamp(y,(int)monitor.rcWork.top,(int)std::max(monitor.rcWork.top,monitor.rcWork.bottom-height));
 HWND h=existing;
 if(h){auto* data=(MenuData*)GetWindowLongPtrW(h,GWLP_USERDATA);data->caption=caption;data->rows=rows;data->hot=-1;data->first=0;data->visible=visible;SetWindowPos(h,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE);}
 else{auto* data=new MenuData{parent,caption,rows,typography::Font(px(13)),typography::Font(px(11))};data->visible=visible;h=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,wc.lpszClassName,L"BattSkyra",WS_POPUP,x,y,width,height,parent,nullptr,inst,data);if(!h){DeleteObject(data->font);DeleteObject(data->small);delete data;return;}}
 int round=2;DwmSetWindowAttribute(h,33,&round,sizeof(round));SetWindowRgn(h,CreateRoundRectRgn(0,0,width+1,height+1,px(24),px(24)),TRUE);InvalidateRect(h,nullptr,FALSE);ShowWindow(h,SW_SHOW);SetForegroundWindow(h);
}
void Show(HINSTANCE inst,HWND parent,const std::wstring& caption,const std::vector<Row>& rows){ShowAt(inst,parent,nullptr,caption,rows);}
void ShowAnchored(HINSTANCE inst,HWND parent,HWND anchor,const std::wstring& caption,const std::vector<Row>& rows){ShowAt(inst,parent,anchor,caption,rows);}
}
