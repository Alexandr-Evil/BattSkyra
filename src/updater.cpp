#include "updater.h"
#include "environment.h"
#include "branding.h"
#include "typography.h"
#include "i18n.h"
#include <commdlg.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <memory>
#include <thread>
#include <algorithm>

namespace updater {
namespace {
constexpr wchar_t pref[]=L"Software\\BattSky";
constexpr wchar_t skipName[]=L"SkipRelease";
constexpr wchar_t className[]=L"BattSkyUpdateDialog";
enum {Action=110,Later,Skip,Notes,Link};
enum class State { Checking,Current,Available,Loading,Ready,Failed,Launching };
struct Window {
    HWND h=nullptr,owner=nullptr;
    HFONT title=nullptr,label=nullptr,normal=nullptr,small=nullptr;
    HBRUSH panel=nullptr;
    COLORREF background,card,ink,sub,accent,control;
    int dpi=96;
    bool dark=false,zip=false;
    State state=State::Checking;
    releases::Result release;
    std::shared_ptr<Download> job;
    std::wstring status;
} ui;
int P(int x){return MulDiv(x,ui.dpi,96);}
std::wstring T(const wchar_t* key){return i18n::T(key);}
std::wstring Plain(const std::wstring& notes){
    std::wstring out;
    for(size_t i=0;i<notes.size();++i){
        auto ch=notes[i];
        if(ch==L'\r'||ch==L'\0'||(ch>=0x202A&&ch<=0x202E)||(ch>=0x2066&&ch<=0x2069))continue;
        if(ch==L'\n'){out+=L"\r\n";continue;}
        if(ch==L'#'&&(out.empty()||out.back()==L'\n')){
            while(i+1<notes.size()&&(notes[i+1]==L'#'||notes[i+1]==L' '))++i;
            continue;
        }
        if(ch==L'*'&&i+1<notes.size()&&notes[i+1]==L'*'){++i;continue;}
        if(ch==L']'&&i+1<notes.size()&&notes[i+1]==L'('){auto end=notes.find(L')',i+2);if(end!=notes.npos){i=end;continue;}}
        if(ch==L'['||ch==L'`')continue;
        if(ch==L'-'&&(out.empty()||out.back()==L'\n'))ch=L'•';
        out+=ch;
    }
    return out;
}
void Draw(HDC dc,const std::wstring& s,HFONT f,COLORREF color,RECT rect,UINT flags=DT_LEFT){
    auto prev=SelectObject(dc,f);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,s.c_str(),-1,&rect,flags|DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|(i18n::RTL()?DT_RTLREADING:0));SelectObject(dc,prev);
}
void Box(HDC dc,RECT r,COLORREF color,int radius=10){
    auto brush=CreateSolidBrush(color);auto old=SelectObject(dc,brush);auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    RoundRect(dc,r.left,r.top,r.right,r.bottom,P(radius*2),P(radius*2));SelectObject(dc,pen);SelectObject(dc,old);DeleteObject(brush);
}
RECT R(int x,int y,int w,int h){return {P(x),P(y),P(x+w),P(y+h)};}
const releases::Asset& Asset(){return ui.zip?ui.release.zip:ui.release.setup;}
void Paint(HDC dc){
    RECT r;GetClientRect(ui.h,&r);auto bg=CreateSolidBrush(ui.background);FillRect(dc,&r,bg);DeleteObject(bg);
    {Gdiplus::Graphics g(dc);branding::DrawMark(g,Gdiplus::RectF((float)P(23),(float)P(23),(float)P(40),(float)P(40)));}
    auto heading=ui.state==State::Checking?T(L"Проверяем GitHub…"):ui.state==State::Current?T(L"Обновлений нет"):
        ui.state==State::Failed?T(L"Ошибка обновления"):ui.state==State::Loading?T(L"Загрузка обновления"):
        ui.state==State::Ready?T(L"Загрузка завершена"):T(L"Доступно обновление");
    Draw(dc,heading,ui.title,ui.ink,R(76,14,445,32));
    Draw(dc,L"BattSkyra  /  GitHub · Alexandr-Evil",ui.small,ui.sub,R(77,46,442,20));
    Box(dc,R(22,82,496,78),ui.card);
    Draw(dc,T(L"Установленная версия"),ui.small,ui.sub,R(40,90,200,23));
    Draw(dc,releases::version,ui.label,ui.ink,R(40,113,190,32));
    Draw(dc,L"→",ui.title,ui.sub,R(226,102,40,36),DT_CENTER);
    Draw(dc,T(L"На GitHub"),ui.small,ui.sub,R(285,90,210,23));
    auto remote=ui.release.tag.empty()?std::wstring(L"—"):ui.release.tag+(ui.release.preview?L" · Pre-release":L"");
    Draw(dc,remote,ui.label,ui.accent,R(285,113,222,32));
    Draw(dc,T(L"Что нового"),ui.label,ui.ink,R(23,167,265,36));
    Box(dc,R(22,205,496,178),ui.card);
    std::wstring caption=ui.status;
    if(ui.state==State::Loading&&ui.job){
        int percent=ui.job->progress.load();caption=T(L"Загрузка обновления")+L"  "+std::to_wstring(percent)+L"%";
        Box(dc,R(23,416,494,5),ui.control,2);if(percent)Box(dc,R(23,416,494*percent/100,5),ui.accent,2);
    }
    Draw(dc,caption,ui.small,ui.state==State::Failed?(ui.dark?RGB(255,161,153):RGB(166,39,36)):ui.sub,R(24,388,494,25));
}
void Refresh(){
    auto set=[](int id,const std::wstring& text){SetDlgItemTextW(ui.h,id,text.c_str());};
    bool busy=ui.state==State::Loading;
    bool ready=ui.state==State::Ready;
    bool update=ui.state==State::Available;
    set(Later,busy?T(L"Отмена"):update||ready?T(L"Позже"):T(L"Закрыть"));
    set(Action,ready?(ui.zip?T(L"Сохранить ZIP"):T(L"Установить")):update?(ui.zip?T(L"Скачать ZIP"):T(L"Скачать и установить")):T(L"Проверить снова"));
    ShowWindow(GetDlgItem(ui.h,Skip),update?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(ui.h,Action),busy||ui.state==State::Checking||ui.state==State::Launching?SW_HIDE:SW_SHOW);
    RedrawWindow(ui.h,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
void Fill(const releases::Result& release,bool checking){
    ui.job.reset();ui.release=release;ui.zip=!Installed();
    std::wstring text=Plain(release.notes);
    if(checking){ui.state=State::Checking;ui.status=T(L"Проверяем GitHub…");}
    else if(!release.ok){ui.state=State::Failed;ui.status=T(L"GitHub недоступен");}
    else if(!releases::Newer(release.tag)){
        ui.state=State::Current;ui.status=release.tag.empty()?T(L"Нет подходящих выпусков"):T(L"Установлена актуальная версия");
    }else if(!Asset().valid()){
        ui.state=State::Failed;ui.status=T(L"Файл обновления недоступен");
    }else{
        ui.state=State::Available;
        wchar_t size[64];swprintf(size,64,L"%.1f MB",Asset().size/1048576.0);
        ui.status=std::wstring(ui.zip?L"ZIP · ":L"Setup · ")+size+L"  ·  SHA-256  ·  "+(ui.zip?T(L"Ручная распаковка"):T(L"Установка после подтверждения"));
    }
    if(text.empty())text=ui.status;
    auto edit=GetDlgItem(ui.h,Notes);
    SetWindowTextW(edit,text.c_str());
    ShowScrollBar(edit,SB_VERT,FALSE);
    auto dc=GetDC(edit);auto old=SelectObject(dc,ui.normal);
    TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);SelectObject(dc,old);ReleaseDC(edit,dc);
    RECT area{};SendMessageW(edit,EM_GETRECT,0,(LPARAM)&area);
    if(SendMessageW(edit,EM_GETLINECOUNT,0,0)*tm.tmHeight>area.bottom-area.top)ShowScrollBar(edit,SB_VERT,TRUE);
    SendMessageW(edit,EM_SETSEL,0,0);SendMessageW(edit,EM_SCROLLCARET,0,0);Refresh();
}
void Start(){
    if(!releases::Newer(ui.release.tag)||!Asset().valid())return;
    auto job=std::make_shared<Download>();ui.job=job;ui.state=State::Loading;Refresh();
    if(!SetTimer(ui.h,1,100,nullptr)){ui.state=State::Failed;ui.status=T(L"Ошибка загрузки");Refresh();return;}
    environment::NetworkJob(true);
    try{
        std::thread([job,r=ui.release,z=ui.zip]{
            try{Fetch(*job,r,z);}catch(...){job->error=L"Ошибка загрузки";job->verified=false;}
            job->done.store(true);environment::NetworkJob(false);
        }).detach();
    }catch(...){environment::NetworkJob(false);job->error=L"Ошибка загрузки";job->done=true;}
}
void Accept(){
    auto job=ui.job;
    if(!job||!job->done||!job->verified||!releases::Newer(ui.release.tag))return;
    auto candidate=ui.release;bool zip=ui.zip;
    if(!zip&&MessageBoxW(ui.h,T(L"SHA-256 совпадает с GitHub. Подпись издателя не проверена. Запустить мастер установки? Программа закроется при обновлении.").c_str(),L"BattSkyra",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
    if(!ui.h||job!=ui.job)return;
    wchar_t name[MAX_PATH]{};
    if(zip){
        lstrcpynW(name,candidate.zip.name.c_str(),MAX_PATH);
        OPENFILENAMEW dlg{sizeof(dlg)};dlg.hwndOwner=ui.h;dlg.lpstrFilter=L"ZIP\0*.zip\0\0";dlg.lpstrFile=name;dlg.nMaxFile=MAX_PATH;dlg.lpstrDefExt=L"zip";
        dlg.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
        if(!GetSaveFileNameW(&dlg)||!ui.h||job!=ui.job)return;
    }
    HANDLE lock=CreateFileW(job->path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    bool verified=lock!=INVALID_HANDLE_VALUE&&Verify(lock,zip?candidate.zip:candidate.setup)&&
        (zip||InstallerVersion(job->path,candidate.tag));
    bool ok=false;
    if(verified&&zip){
        size_t len=wcslen(name);
        ok=len>4&&!_wcsicmp(name+len-4,L".zip")&&CopyFileW(job->path.c_str(),name,TRUE);
    }else if(verified&&Installed()){
        SHELLEXECUTEINFOW shell{sizeof(shell)};shell.hwnd=ui.h;shell.lpVerb=L"open";shell.lpFile=job->path.c_str();
        shell.lpDirectory=job->dir.c_str();shell.lpParameters=L"/BattSkyraUpdate=1";
        shell.nShow=SW_SHOWNORMAL;shell.fMask=SEE_MASK_NOASYNC;
        ok=ShellExecuteExW(&shell)!=FALSE;
        if(ok)job->keep=true;
    }
    if(lock!=INVALID_HANDLE_VALUE)CloseHandle(lock);
    if(!ui.h||job!=ui.job)return;
    if(ok){
        if(zip)MessageBoxW(ui.h,T(L"ZIP сохранён. Закройте программу и распакуйте архив в отдельную папку.").c_str(),L"BattSkyra",MB_OK|MB_ICONINFORMATION);
        Close();return;
    }
    if(!verified){ui.state=State::Failed;ui.status=T(L"Файл не прошёл проверку");ui.job.reset();}
    else ui.status=zip?T(L"Выберите другое имя для ZIP"):T(L"Запуск отменён или недоступен");
    Refresh();
}

void Tick(){
    if(!ui.job||ui.state!=State::Loading)return;
    if(!ui.job->done.load()){auto area=R(20,386,500,40);InvalidateRect(ui.h,&area,FALSE);return;}
    KillTimer(ui.h,1);
    if(!ui.job->verified){ui.state=State::Failed;ui.status=T(ui.job->error.c_str());ui.job.reset();}
    else {ui.state=State::Ready;ui.status=T(L"Размер и SHA-256 совпадают с данными GitHub");}
    Refresh();
}
LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_CREATE:{
        ui.h=h;ui.title=typography::Font(P(22),FW_SEMIBOLD);ui.label=typography::Font(P(16),FW_SEMIBOLD);
        ui.normal=typography::Font(P(14));ui.small=typography::Font(P(13));
        auto add=[&](int id,const wchar_t* text,int x,int y,int width,int height){
            HWND child=CreateWindowExW(0,id==Notes?L"EDIT":L"BUTTON",text,WS_VISIBLE|WS_CHILD|WS_TABSTOP|
                (id==Notes?ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY|WS_VSCROLL:BS_OWNERDRAW),P(x),P(y),P(width),P(height),h,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
            SendMessageW(child,WM_SETFONT,(WPARAM)(id==Notes?ui.normal:ui.small),TRUE);
        };
        add(Link,L"GitHub ↗",399,169,118,30);add(Notes,L"",37,218,468,151);
        add(Skip,T(L"Пропустить версию").c_str(),22,434,164,38);add(Later,L"",198,434,104,38);add(Action,L"",312,434,206,38);
        return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);Paint(dc);EndPaint(h,&ps);return 0;}
    case WM_PRINTCLIENT:Paint((HDC)w);return 0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w,ui.ink);SetBkColor((HDC)w,ui.card);return (LRESULT)ui.panel;
    case WM_DRAWITEM:{
        auto b=(DRAWITEMSTRUCT*)l;auto dc=b->hDC;auto rect=b->rcItem;
        bool primary=b->CtlID==Action,flat=b->CtlID==Skip||b->CtlID==Link;
        auto bg=CreateSolidBrush(ui.background);FillRect(dc,&rect,bg);DeleteObject(bg);
        Box(dc,rect,primary?RGB(0,104,192):flat?ui.background:ui.control,8);
        wchar_t label[128]{};GetWindowTextW(b->hwndItem,label,128);
        if(b->itemState&ODS_SELECTED)OffsetRect(&rect,0,1);
        Draw(dc,label,ui.small,primary?RGB(255,255,255):flat?ui.accent:ui.ink,rect,DT_CENTER);
        if((b->itemState&ODS_FOCUS)&&!(b->itemState&ODS_NOFOCUSRECT)){InflateRect(&rect,-4,-4);DrawFocusRect(dc,&rect);}
        return TRUE;
    }
    case WM_TIMER:Tick();return 0;
    case WM_COMMAND:
        switch(LOWORD(w)){
        case IDCANCEL:case Later:Close();return 0;
        case Link:ShellExecuteW(h,L"open",releases::Page(ui.release.tag).c_str(),nullptr,nullptr,SW_SHOWNORMAL);return 0;
        case Skip:
            if(ui.state==State::Available&&releases::Newer(ui.release.tag)){
                if(RegSetKeyValueW(HKEY_CURRENT_USER,pref,skipName,REG_SZ,ui.release.tag.c_str(),(DWORD)((ui.release.tag.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS)Close();
                else{ui.status=T(L"Не удалось сохранить настройки.");Refresh();}
            }return 0;
        case Action:
            if(ui.state==State::Available)Start();
            else if(ui.state==State::Ready)Accept();
            else if(ui.state==State::Failed||ui.state==State::Current)PostMessageW(ui.owner,CheckNow,0,0);
            return 0;
        }break;
    case WM_CLOSE:Close();return 0;
    case WM_DESTROY:
        KillTimer(h,1);if(ui.job)ui.job->cancel=true;
        for(auto f:{ui.title,ui.label,ui.normal,ui.small})DeleteObject(f);
        DeleteObject(ui.panel);ui=Window{};return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
}
bool Skipped(const std::wstring& tag){
    wchar_t data[48]{};DWORD bytes=sizeof(data);
    return RegGetValueW(HKEY_CURRENT_USER,pref,skipName,RRF_RT_REG_SZ,nullptr,data,&bytes)==ERROR_SUCCESS&&tag==data;
}
void Show(HWND owner,const releases::Result& result,bool checking,bool dark,bool passive){
    if(ui.h){
        if(!ui.job)Fill(result,checking);
        if(!passive){ShowWindow(ui.h,SW_RESTORE);SetForegroundWindow(ui.h);}return;
    }
    auto inst=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};wc.lpfnWndProc=Proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.lpszClassName=className;RegisterClassW(&wc);
    ui.owner=owner;ui.dark=dark;ui.background=dark?RGB(32,32,34):RGB(245,246,249);ui.card=dark?RGB(45,45,49):RGB(255,255,255);
    ui.ink=dark?RGB(245,245,249):RGB(31,36,47);ui.sub=dark?RGB(190,194,206):RGB(83,92,108);
    ui.accent=dark?RGB(133,205,255):RGB(0,95,171);ui.control=dark?RGB(59,60,66):RGB(227,231,238);
    ui.panel=CreateSolidBrush(ui.card);
    POINT cursor{};GetCursorPos(&cursor);MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST),&mi);
    auto work=mi.rcWork;int width=work.right-work.left,height=work.bottom-work.top;
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;
    int system=GetDpiForSystem();RECT frame{};AdjustWindowRectExForDpi(&frame,style,FALSE,0,system);
    ui.dpi=std::max(1,std::min({system,(int)(width-frame.right+frame.left-12)*96/540,(int)(height-frame.bottom+frame.top-12)*96/495}));
    int ww=P(540)+frame.right-frame.left,hh=P(495)+frame.bottom-frame.top;
    HWND h=CreateWindowExW(WS_EX_APPWINDOW,className,T(L"Обновление BattSkyra").c_str(),style,work.left+(width-ww)/2,work.top+(height-hh)/2,ww,hh,nullptr,nullptr,inst,nullptr);
    if(!h){if(ui.panel)DeleteObject(ui.panel);ui=Window{};return;}
    BOOL night=dark;DwmSetWindowAttribute(h,20,&night,sizeof(night));DwmSetWindowAttribute(h,35,&ui.background,sizeof(ui.background));
    Fill(result,checking);
#ifndef BATTSKYRA_UPDATE_PREVIEW
    ShowWindow(h,passive?SW_SHOWNOACTIVATE:SW_SHOWNORMAL);
    if(!passive){SetForegroundWindow(h);SetFocus(GetDlgItem(h,Later));}
#endif
}
void Complete(const releases::Result& result){
    if(ui.h&&!ui.job&&ui.state==State::Checking)Fill(result,false);
}
void Close(){if(ui.h)DestroyWindow(ui.h);}
bool Translate(MSG* msg){return ui.h&&IsDialogMessageW(ui.h,msg);}
}
