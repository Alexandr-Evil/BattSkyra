#include "lockscreen.h"
#include "appearance.h"
#include <roapi.h>
#include <winstring.h>
#include <inspectable.h>
#include <asyncinfo.h>
#include <shcore.h>
#include <shlwapi.h>
#include <gdiplus.h>
#include <mutex>
#include <atomic>
#include <chrono>
#include <thread>
#include <condition_variable>
#include <algorithm>

// Keep the COM interface externally visible: implementations are provided by WinRT,
// not this translation unit (GCC must not devirtualize its calls as unreachable).
struct LockStatics:IInspectable {
 virtual HRESULT STDMETHODCALLTYPE OriginalImageFile(IInspectable**)=0;
 virtual HRESULT STDMETHODCALLTYPE GetImageStream(IUnknown**)=0;
 virtual HRESULT STDMETHODCALLTYPE SetImageFileAsync(IUnknown*,IInspectable**)=0;
 virtual HRESULT STDMETHODCALLTYPE SetImageStreamAsync(IUnknown*,IInspectable**)=0;
};
namespace {
const GUID lockIID={0x3ee9d3ad,0xb607,0x40ae,{0xb4,0x26,0x76,0x31,0xd9,0x82,0x12,0x69}};
const GUID randomIID={0x905a0fe1,0xbc53,0x11df,{0x8c,0x49,0,0x1e,0x4f,0xc6,0x86,0xda}};
const GUID asyncIID={0x36,0,0,{0xc0,0,0,0,0,0,0,0x46}};
std::mutex mutex;std::condition_variable cv;std::thread worker;
bool pending=false;std::atomic<bool> stop{false};AppSettings config;std::vector<WidgetItem> items;
HWND notify;UINT message;std::wstring lastSignature;
bool Exists(const std::wstring&p){return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES;}
#ifndef BATTSKYRA_LOCK_TEST
HRESULT Apply(LockStatics* api,const std::wstring&file){
 IStream* stream=nullptr;HRESULT hr=SHCreateStreamOnFileEx(file.c_str(),STGM_READ|STGM_SHARE_DENY_WRITE,0,FALSE,nullptr,&stream);if(FAILED(hr))return hr;
 IUnknown* random=nullptr;hr=CreateRandomAccessStreamOverStream(stream,BSOS_DEFAULT,randomIID,(void**)&random);stream->Release();if(FAILED(hr))return hr;
 IInspectable* action=nullptr;hr=api->SetImageStreamAsync(random,&action);random->Release();
 if(FAILED(hr)||!action)return FAILED(hr)?hr:E_FAIL;
 IAsyncInfo* info=nullptr;
 hr=action->QueryInterface(asyncIID,(void**)&info);
 action->Release();
 if(FAILED(hr)||!info)return FAILED(hr)?hr:E_FAIL;
 AsyncStatus state=Started;
 const auto until=GetTickCount64()+15000;
 while(!stop&&state==Started&&GetTickCount64()<until){
   hr=info->get_Status(&state);
   if(FAILED(hr))break;
   if(state==Started)Sleep(50);
 }
 if(state==Started){
   info->Cancel();
   if(SUCCEEDED(hr))hr=stop?E_ABORT:HRESULT_FROM_WIN32(ERROR_TIMEOUT);
 }else{
   if(state==Error){
     HRESULT error=E_FAIL;
     hr=SUCCEEDED(info->get_ErrorCode(&error))&&FAILED(error)?error:E_FAIL;
   }else if(state!=Completed)hr=E_ABORT;
   info->Close();
 }
 info->Release();return hr;
}
HRESULT Backup(LockStatics*api,const std::wstring&path){
 IUnknown* random=nullptr;HRESULT hr=api->GetImageStream(&random);if(FAILED(hr))return hr;
 if(!random)return E_FAIL;
 IStream* stream=nullptr;hr=CreateStreamOverRandomAccessStream(random,IID_IStream,(void**)&stream);random->Release();if(FAILED(hr))return hr;
 IStream* out=nullptr;const auto& temp=path;hr=SHCreateStreamOnFileEx(temp.c_str(),STGM_CREATE|STGM_WRITE|STGM_SHARE_EXCLUSIVE,0,TRUE,nullptr,&out);
 if(SUCCEEDED(hr)){STATSTG stat{};hr=stream->Stat(&stat,STATFLAG_NONAME);if(SUCCEEDED(hr)&&(stat.cbSize.QuadPart==0||stat.cbSize.QuadPart>256*1024*1024))hr=E_FAIL;if(SUCCEEDED(hr)){ULARGE_INTEGER read{},written{};hr=stream->CopyTo(out,stat.cbSize,&read,&written);if(read.QuadPart!=stat.cbSize.QuadPart||written.QuadPart!=stat.cbSize.QuadPart)hr=E_FAIL;}out->Release();if(FAILED(hr))DeleteFileW(temp.c_str());}stream->Release();return hr;
}
struct Session {
 LockStatics* api=nullptr;
 ~Session(){if(api)api->Release();}
 bool Open(){
   HSTRING cls=nullptr;const wchar_t name[]=L"Windows.System.UserProfile.LockScreen";
   if(FAILED(WindowsCreateString(name,ARRAYSIZE(name)-1,&cls)))return false;
   HRESULT hr=RoGetActivationFactory(cls,lockIID,(void**)&api);
   WindowsDeleteString(cls);return SUCCEEDED(hr)&&api;
 }
 bool Snapshot(const std::wstring& path){return SUCCEEDED(Backup(api,path));}
 bool Set(const std::wstring& path){return SUCCEEDED(Apply(api,path));}
};
#endif
HRESULT Compose(const AppSettings&s,const std::vector<WidgetItem>&list,const std::wstring&source,const std::wstring&out){
 using namespace Gdiplus;Bitmap background(source.c_str());if(background.GetLastStatus()!=Ok)return E_FAIL;
 const int w=background.GetWidth(),h=background.GetHeight();if(w<100||h<100||w>16000||h>16000)return E_FAIL;
 Bitmap canvas(w,h,PixelFormat32bppARGB);Graphics g(&canvas);if(g.DrawImage(&background,0,0,w,h)!=Ok)return E_FAIL;
 int dpi=std::max(48,MulDiv(h,96*s.lockscreenScale,1080*100));auto strip=widget::RenderStrip(list,dpi,false,appearance::LockscreenColor(s.taskbarColor));
 if(strip.width>w-40){dpi=std::max(24,MulDiv(dpi,w-40,strip.width));strip=widget::RenderStrip(list,dpi,false,appearance::LockscreenColor(s.taskbarColor));}
 if(strip.width<=0||strip.height<=0||strip.pixels.size()!=size_t(strip.width)*strip.height)return E_FAIL;
 Bitmap overlay(strip.width,strip.height,strip.width*4,PixelFormat32bppPARGB,(BYTE*)strip.pixels.data());if(g.DrawImage(&overlay,(w-strip.width)/2,h-h/11-strip.height,strip.width,strip.height)!=Ok)return E_FAIL;g.Flush();
 const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};return canvas.Save(out.c_str(),&png,nullptr)==Ok?S_OK:E_FAIL;
}

// Equality, not similarity: never take ownership of a different photo.
enum class Match { Same, Different, Unknown };
Match Compare(const std::wstring& a,const std::wstring& b){
 using namespace Gdiplus;
 Bitmap x(a.c_str()),y(b.c_str());
 if(x.GetLastStatus()!=Ok||y.GetLastStatus()!=Ok)return Match::Unknown;
 UINT w=x.GetWidth(),h=x.GetHeight();
 if(!w||!h||w>16000||h>16000||!y.GetWidth()||!y.GetHeight())return Match::Unknown;
 if(w!=y.GetWidth()||h!=y.GetHeight())return Match::Different;
 Rect rect(0,0,w,h);BitmapData p{},q{};
 if(x.LockBits(&rect,ImageLockModeRead,PixelFormat32bppARGB,&p)!=Ok)return Match::Unknown;
 Match result=Match::Unknown;
 if(y.LockBits(&rect,ImageLockModeRead,PixelFormat32bppARGB,&q)==Ok){
   result=Match::Same;
   for(int i=0;i<int(h);++i){
     if(memcmp((BYTE*)p.Scan0+i*p.Stride,(BYTE*)q.Scan0+i*q.Stride,w*4)){
       result=Match::Different;break;
     }
   }
   y.UnlockBits(&q);
 }
 x.UnlockBits(&p);return result;
}
struct SnapshotFile {
 std::wstring path;
 ~SnapshotFile(){if(!path.empty())DeleteFileW(path.c_str());}
 bool Create(const std::wstring& dir){
   wchar_t name[MAX_PATH]{};
   if(!GetTempFileNameW(dir.c_str(),L"bsl",0,name))return false;
   path=name;return true;
 }
};
enum class Result { Updated, Off, Changed, Failed };
bool Remove(const std::wstring& path){
 return DeleteFileW(path.c_str())||GetLastError()==ERROR_FILE_NOT_FOUND;
}
Result Run(const AppSettings&s,const std::vector<WidgetItem>&list){
 const auto dir=settings::DataDirectory();if(dir.empty())return Result::Failed;
 const auto backup=dir+L"\\lockscreen-original.image",marker=dir+L"\\lockscreen-applied.flag",
            output=dir+L"\\lockscreen-widget.png",next=dir+L"\\lockscreen-pending.png";
 const bool restoring=!s.lockscreenEnabled||list.empty();
 // Treat inaccessible state as an error, not as a fresh installation.
 for(auto path:{&backup,&marker,&output,&next}){
   DWORD attr=GetFileAttributesW(path->c_str());
   if(attr==INVALID_FILE_ATTRIBUTES){if(GetLastError()!=ERROR_FILE_NOT_FOUND)return Result::Failed;}
   else if(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return Result::Failed;
 }
 const bool marked=Exists(marker),saved=Exists(backup),old=Exists(output),staged=Exists(next);
 if(restoring&&!marked&&!old&&!staged)return Result::Off;
 if(marked&&(!saved||(!old&&!staged)))return Result::Failed;
 Session api;SnapshotFile current;
 if(stop||!api.Open()||!current.Create(dir)||!api.Snapshot(current.path))return Result::Failed;
 auto compare=[&](const std::wstring& file){return Compare(current.path,file);};
 auto prev=old?compare(output):Match::Different;
 auto candidate=staged?compare(next):Match::Different;
 bool ours=prev==Match::Same||candidate==Match::Same;
 if(!ours&&(prev==Match::Unknown||candidate==Match::Unknown))return Result::Failed;
 if(!saved&&(old||staged))return ours?Result::Failed:Result::Changed; // orphan PNG: don't adopt the current screen
 if(saved){
   auto original=compare(backup);
   if(original==Match::Unknown||(ours&&original==Match::Same))return Result::Failed;
   // User or Spotlight changed the background. Freeze this generation, including
   // legacy receipts: do not adopt an unrecognised (possibly re-encoded) widget.
   if(!ours&&original!=Match::Same)return Result::Changed;
   // An old partial update might have saved another generation of the overlay.
   if((old&&Compare(backup,output)==Match::Same)||(staged&&Compare(backup,next)==Match::Same))return Result::Failed;
 }
 if(restoring){
   if(!saved)return Result::Changed;
   if(ours){
     SnapshotFile check;
     if(stop||!check.Create(dir)||!api.Snapshot(check.path)||compare(check.path)!=Match::Same||stop||
        !api.Set(backup)||!api.Snapshot(current.path)||compare(backup)!=Match::Same)return Result::Failed;
   }
   if(!Remove(marker)||!Remove(next)||!Remove(output)||!Remove(backup))return Result::Failed;
   return Result::Off;
 }
 if(!saved){
   // Publish a complete snapshot without ever replacing an existing backup.
   SnapshotFile copy;
   if(compare(current.path)!=Match::Same||!copy.Create(dir)||!CopyFileW(current.path.c_str(),copy.path.c_str(),FALSE)||
      !MoveFileExW(copy.path.c_str(),backup.c_str(),MOVEFILE_WRITE_THROUGH))return Result::Failed;
   copy.path.clear();
 }
 // Keep the previous receipt until Windows has actually switched images. Both
 // slots are recognised after an interrupted apply or failed atomic rename.
 if(candidate==Match::Same&&!MoveFileExW(next.c_str(),output.c_str(),MOVEFILE_REPLACE_EXISTING))return Result::Failed;
 const auto& source=s.lockscreenBackground.empty()?backup:s.lockscreenBackground;
 if(!s.lockscreenBackground.empty()){
   for(auto file:{&output,&next})if(Exists(*file)&&Compare(source,*file)!=Match::Different)return Result::Failed;
 }
 SnapshotFile rendered;
 if(stop||!rendered.Create(dir)||FAILED(Compose(s,list,source,rendered.path))||
    Compare(rendered.path,backup)!=Match::Different)return Result::Failed;
 if(!MoveFileExW(rendered.path.c_str(),next.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return Result::Failed;
 rendered.path.clear();
 HANDLE flag=CreateFileW(marker.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(flag==INVALID_HANDLE_VALUE)return Result::Failed;
 CloseHandle(flag);
 SnapshotFile check;
 if(stop||!check.Create(dir)||!api.Snapshot(check.path)||compare(check.path)!=Match::Same||stop||!api.Set(next))return Result::Failed;
 if(!MoveFileExW(next.c_str(),output.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return Result::Failed;
 return Result::Updated;
}
const wchar_t* Description(Result r){
 switch(r){
 case Result::Off:return L"Локскрин: виджет отключён";
 case Result::Updated:return L"Локскрин: фон с виджетом обновлён";
 case Result::Changed:return L"Локскрин: фон изменён извне, резерв сохранён";
 default:return L"Локскрин: операция не выполнена, повторим позже";
 }
}
void Work(){
 for(;;){
   AppSettings s;std::vector<WidgetItem> list;
   {
     std::unique_lock<std::mutex> lock(mutex);
     cv.wait(lock,[]{return pending||stop;});if(stop)break;
     s=config;list=items;pending=false;
   }
   Result r=Result::Failed;
   if(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED))){
     r=Run(s,list);RoUninitialize();
   }
   std::unique_lock<std::mutex> lock(mutex);
   if(stop)break;
   if(pending)continue;
   auto* result=new std::wstring(Description(r));
   if(!notify||!PostMessageW(notify,message,0,(LPARAM)result))delete result;
   if(r==Result::Failed){
     lastSignature.clear();
     if(!cv.wait_for(lock,std::chrono::seconds(30),[]{return pending||stop;}))pending=true;
   }
 }
}
}
namespace lockscreen {
int RestoreForUninstall(){
 if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return 1;
 Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;
 int code=1;
 if(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok){
   code=Run(AppSettings{},{})==Result::Failed?1:0;
   Gdiplus::GdiplusShutdown(token);
 }
 RoUninitialize();return code;
}
void Start(HWND h,UINT m){notify=h;message=m;stop=false;pending=false;lastSignature.clear();worker=std::thread(Work);}
void Update(const AppSettings&s,const std::vector<WidgetItem>&list){
 std::wstring sig=std::to_wstring(s.lockscreenEnabled)+L":"+std::to_wstring(s.lockscreenScale)+L":"+std::to_wstring(s.taskbarColor)+s.lockscreenBackground;for(const auto&i:list)sig+=L"|"+std::to_wstring((int)i.kind)+L":"+std::to_wstring((int)i.type)+L":"+std::to_wstring(i.condition)+L":"+std::to_wstring(i.percent)+i.text+std::to_wstring(i.dim)+std::to_wstring(i.charging);
 std::lock_guard<std::mutex> lock(mutex);if(stop||sig==lastSignature)return;lastSignature=sig;config=s;items=list;pending=true;cv.notify_one();
}
void Stop(){{std::lock_guard<std::mutex> lock(mutex);stop=true;}cv.notify_one();if(worker.joinable())worker.join();}
}
