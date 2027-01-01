// Standalone mock: WinRT lock screen calls are compiled out, including SetImageStreamAsync.
#define BATTSKYRA_LOCK_TEST
#include "../src/lockscreen.h"
#include <cassert>
#include <filesystem>
#include <atomic>
namespace {
std::wstring dir,screen;
std::atomic<int> calls{0},queries{0};
bool failSet=false,failQuery=false;
int changeAt=0;std::wstring external;
struct Session {
 bool Open(){return true;}
 bool Snapshot(const std::wstring& path){
   if(++queries==changeAt)assert(CopyFileW(external.c_str(),screen.c_str(),FALSE));
   return !failQuery&&CopyFileW(screen.c_str(),path.c_str(),FALSE);
 }
 bool Set(const std::wstring& path){++calls;return !failSet&&CopyFileW(path.c_str(),screen.c_str(),FALSE);}
};
}
std::wstring settings::DataDirectory(){return dir;}
PixelImage widget::RenderStrip(const std::vector<WidgetItem>& list,int,bool,COLORREF){
 return {20,20,std::vector<DWORD>(400,list.front().percent==50?0xff00ff00u:0xffff0000u)};
}
#include "../src/lockscreen.cpp"
void Paint(const std::wstring& path,DWORD color){
 using namespace Gdiplus;
 Bitmap bitmap(320,240);Graphics g(&bitmap);g.Clear(Color(color));
 const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
 assert(bitmap.Save(path.c_str(),&png,nullptr)==Ok);
}
int main(){
 namespace fs=std::filesystem;
 dir=(fs::current_path()/(L"mock-lock-"+std::to_wstring(GetCurrentProcessId()))).wstring();
 assert(fs::create_directory(dir));
 auto file=[](const wchar_t* name){return (fs::path(dir)/name).wstring();};
 screen=file(L"screen.png");
 const auto original=file(L"original.png"),backup=file(L"lockscreen-original.image"),
   marker=file(L"lockscreen-applied.flag"),output=file(L"lockscreen-widget.png"),next=file(L"lockscreen-pending.png");
 assert(lockscreen::RestoreForUninstall()==0&&queries==0);
 Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;
 assert(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
 Paint(original,0xff222222);fs::copy_file(original,screen);
 AppSettings settings;settings.lockscreenEnabled=true;
 std::vector<WidgetItem> list(1);
 assert(Run(settings,list)==Result::Updated&&Exists(marker)&&Exists(output));
 assert(Compare(backup,original)==Match::Same);
 list.front().percent=50;failSet=true;
 assert(Run(settings,list)==Result::Failed&&Compare(output,screen)==Match::Same&&Exists(next));
 assert(lockscreen::RestoreForUninstall()!=0&&Exists(backup)&&Exists(marker));
 failSet=false;failQuery=true;
 assert(lockscreen::RestoreForUninstall()!=0&&Exists(backup));
 failQuery=false;
 fs::copy_file(next,screen,fs::copy_options::overwrite_existing); // interrupted commit
 assert(lockscreen::RestoreForUninstall()==0&&Compare(screen,original)==Match::Same);
 assert(!Exists(marker)&&!Exists(backup)&&!Exists(output)&&!Exists(next));
 assert(Run(settings,list)==Result::Updated);
 fs::remove(marker); // legacy lost flag: never copy the overlay into the backup
 assert(Run(settings,list)==Result::Updated&&Compare(backup,original)==Match::Same);
 fs::remove(backup);
 int before=calls;
 assert(Run(settings,list)==Result::Failed&&lockscreen::RestoreForUninstall()!=0&&calls==before);
 fs::copy_file(original,backup);
 external=file(L"external.png");Paint(external,0xff333333);
 changeAt=queries+2; // another program changes the photo during the restore check
 assert(lockscreen::RestoreForUninstall()!=0&&calls==before&&Compare(screen,external)==Match::Same);
 assert(Run(settings,list)==Result::Changed&&lockscreen::RestoreForUninstall()==0);
 assert(calls==before&&Exists(backup)&&Exists(marker)&&Compare(screen,original)==Match::Different);
 // Failed identical requests are retryable; stop interrupts the retry timer.
 failQuery=true;int start=queries;
 lockscreen::Start(nullptr,WM_APP+1);
 for(int i=0;i<100&&queries<start+2;++i){lockscreen::Update(settings,list);Sleep(10);}
 auto t=GetTickCount64();lockscreen::Stop();assert(GetTickCount64()-t<2000&&queries>=start+2);
 Gdiplus::GdiplusShutdown(token);fs::remove_all(dir);
 puts("lockscreen_restore_test: ok");
}
