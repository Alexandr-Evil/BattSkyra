// Render the actual dialog off-screen. Never run the installer or write preferences.
#define BATTSKYRA_UPDATE_PREVIEW
#include "../src/updater.cpp"
#include <cassert>
#include <cstdio>
using namespace updater;
void Snapshot(const wchar_t* file){
    RECT rc;GetClientRect(ui.h,&rc);
    Gdiplus::Bitmap bmp(rc.right,rc.bottom,PixelFormat32bppRGB);
    {Gdiplus::Graphics graphics(&bmp);HDC dc=graphics.GetHDC();
    SendMessageW(ui.h,WM_PRINTCLIENT,(WPARAM)dc,PRF_CLIENT);
    for(int id:{Action,Later,Skip,Notes,Link}){
        auto child=GetDlgItem(ui.h,id);if(!(GetWindowLongW(child,GWL_STYLE)&WS_VISIBLE))continue;
        RECT bounds;GetWindowRect(child,&bounds);MapWindowPoints(nullptr,ui.h,(POINT*)&bounds,2);
        assert(bounds.left>=0&&bounds.top>=0&&bounds.right<=rc.right&&bounds.bottom<=rc.bottom);
        auto saved=SaveDC(dc);SetViewportOrgEx(dc,bounds.left,bounds.top,nullptr);
        IntersectClipRect(dc,0,0,bounds.right-bounds.left,bounds.bottom-bounds.top);
        SendMessageW(child,WM_PRINT,(WPARAM)dc,PRF_CLIENT|PRF_NONCLIENT|PRF_ERASEBKGND);
        RestoreDC(dc,saved);
    }
    graphics.ReleaseHDC(dc);}
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    assert(bmp.Save(file,&png,nullptr)==Gdiplus::Ok);
}
int main(){
    Gdiplus::GdiplusStartupInput startup;ULONG_PTR token=0;
    assert(Gdiplus::GdiplusStartup(&token,&startup,nullptr)==Gdiplus::Ok);
    i18n::Configure(L"ru");
    releases::Result next;next.ok=true;next.preview=true;next.tag=L"v0.9.2";
    next.notes=L"### Пример описания выпуска\n\n- Улучшено отображение заряда устройств.\n- Исправлено обновление прогноза после сна.\n- Дополнены переводы настроек.";
    next.setup={releases::AssetName(next.tag,false),std::string(64,'a'),3700000};
    next.zip={releases::AssetName(next.tag,true),std::string(64,'a'),2500000};
    for(bool dark:{true,false}){
        Show(nullptr,{},true,dark,true);assert(ui.h&&ui.state==State::Checking);
        Complete({});assert(ui.state==State::Failed);
        releases::Result current;current.ok=true;current.tag=releases::version;
        Fill(current,false);assert(ui.state==State::Current);
        Fill(next,false);assert(ui.state==State::Available);
        ui.zip=false;ui.status=L"Setup · 3.5 MB  ·  SHA-256  ·  Установка после подтверждения";Refresh();
        Snapshot(dark?L"build/update-dark.png":L"build/update-light.png");
        ui.job=std::make_shared<Download>();auto testJob=ui.job;ui.state=State::Loading;ui.job->progress=64;
        Refresh();Tick();assert(ui.state==State::Loading);
        if(dark)Snapshot(L"build/update-loading.png");
        ui.job->verified=true;ui.job->done=true;Tick();assert(ui.state==State::Ready);
        SendMessageW(ui.h,WM_COMMAND,Later,0);assert(!ui.h&&testJob->cancel);
    }
    Show(nullptr,next,false,false,true);
    assert(ui.zip&&ui.state==State::Available);
    auto longNotes=next;longNotes.notes=std::wstring(1000,L'x');Fill(longNotes,false);
    assert(GetWindowLongW(GetDlgItem(ui.h,Notes),GWL_STYLE)&WS_VSCROLL);
    auto running=std::make_shared<Download>();ui.state=State::Loading;ui.job=running;Close();
    assert(running->cancel&&!ui.h);
    Gdiplus::GdiplusShutdown(token);puts("Update window: both themes, check, error, current, offer, progress, ready, close passed");
}
