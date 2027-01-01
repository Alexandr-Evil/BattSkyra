#include "updater.h"
#include "environment.h"
#include "app_settings.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <shlobj.h>
#include <cwctype>
#include <vector>

namespace updater {
namespace {
struct Internet {HINTERNET h;~Internet(){if(h)WinHttpCloseHandle(h);}};
struct File {HANDLE h;~File(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}};
constexpr wchar_t uninstall[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{A7B9C9A1-18E3-4E31-91A8-5A1B5F8C0D22}_is1";
bool Prepare(Download& job,const std::wstring& name){
    GUID id{};wchar_t uuid[42]{};
    if(FAILED(CoCreateGuid(&id))||!StringFromGUID2(id,uuid,42))return false;
    auto base=settings::DataDirectory();
    if(base.empty())return false;
    auto folder=base+L"\\Update-"+uuid;
    if(folder.size()+name.size()+20>=MAX_PATH||!CreateDirectoryW(folder.c_str(),nullptr))return false;
    job.dir=folder;job.path=folder+L"\\"+name;
    return true;
}
// Keep the Internet zone marker; do not suppress Windows' download warnings.
bool MarkInternet(const std::wstring& path){
    File zone{CreateFileW((path+L":Zone.Identifier").c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
    constexpr char marker[]="[ZoneTransfer]\r\nZoneId=3\r\n";DWORD n=0;
    return zone.h!=INVALID_HANDLE_VALUE&&WriteFile(zone.h,marker,sizeof(marker)-1,&n,nullptr)&&n==sizeof(marker)-1;
}
}
bool Installed(){
    wchar_t self[MAX_PATH]{};DWORD n=GetModuleFileNameW(nullptr,self,MAX_PATH);
    if(!n||n>=MAX_PATH)return false;
    for(HKEY key:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
        wchar_t dir[MAX_PATH]{};DWORD bytes=sizeof(dir);
        if(RegGetValueW(key,uninstall,L"InstallLocation",RRF_RT_REG_SZ,nullptr,dir,&bytes)!=ERROR_SUCCESS)continue;
        std::wstring path=dir;if(path.empty())continue;
        if(path.back()!=L'\\')path+=L'\\';
        path+=L"BattSkyra.exe";
        if(!_wcsicmp(self,path.c_str()))return true;
    }
    return false;
}
Download::~Download(){
    if(!keep&&!path.empty())DeleteFileW(path.c_str());
    if(!keep&&!dir.empty())RemoveDirectoryW(dir.c_str());
}
bool Verify(HANDLE file,const releases::Asset& asset){
    LARGE_INTEGER size{},zero{};
    if(!asset.valid()||!GetFileSizeEx(file,&size)||size.QuadPart!=asset.size||!SetFilePointerEx(file,zero,nullptr,FILE_BEGIN))return false;
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    bool ok=BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
    BYTE data[32768],digest[32];DWORD count=0,total=0;
    while(ok){
        if(!ReadFile(file,data,sizeof(data),&count,nullptr)){ok=false;break;}
        if(!count)break;
        total+=count;ok=BCryptHashData(hash,data,count,0)>=0;
    }
    if(ok)ok=total==asset.size&&BCryptFinishHash(hash,digest,32,0)>=0;
    if(hash)BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg,0);
    static constexpr char digits[]="0123456789abcdef";
    if(ok)for(int i=0;i<32;i++)if(asset.digest[i*2]!=digits[digest[i]>>4]||asset.digest[i*2+1]!=digits[digest[i]&15])return false;
    return ok;
}
bool InstallerVersion(const std::wstring& path,const std::wstring& tag){
    releases::Version expected{};if(!releases::Parse(tag,expected))return false;
    DWORD dummy=0,len=GetFileVersionInfoSizeW(path.c_str(),&dummy);
    if(!len||len>1024*1024)return false;
    std::vector<BYTE> info(len);
    if(!GetFileVersionInfoW(path.c_str(),0,len,info.data()))return false;
    struct Lang {WORD lang,cp;};Lang* langs=nullptr;UINT bytes=0;
    if(!VerQueryValueW(info.data(),L"\\VarFileInfo\\Translation",(void**)&langs,&bytes)||bytes<sizeof(Lang))return false;
    auto value=[&](const wchar_t* name){
        wchar_t key[128];swprintf(key,128,L"\\StringFileInfo\\%04x%04x\\%ls",langs->lang,langs->cp,name);
        wchar_t* p=nullptr;UINT n=0;std::wstring result;
        if(VerQueryValueW(info.data(),key,(void**)&p,&n)&&n)result=p;
        while(!result.empty()&&iswspace(result.back()))result.pop_back();
        return result;
    };
    releases::Version actual{};
    return value(L"ProductName")==L"BattSkyra"&&value(L"FileDescription")==L"BattSkyra Setup"&&
           releases::Parse(value(L"ProductVersion"),actual)&&actual==expected;
}
bool TrustedRedirect(const std::wstring& url){
    return url.size()<16384&&url.rfind(L"https://release-assets.githubusercontent.com/",0)==0&&
           url.find_first_of(L"\\\r\n\t #")==url.npos;
}
void Fetch(Download& job,const releases::Result& result,bool zip){
    const auto& asset=zip?result.zip:result.setup;
    job.error=L"Файл обновления недоступен";
    if(!result.ok||!asset.valid()||asset.name!=releases::AssetName(result.tag,zip)||asset.name.empty())return;
    auto cancelled=[&]{return job.cancel.load()||environment::Stopping();};
    if(cancelled())return;
    job.error=L"Ошибка загрузки";
    Internet session{WinHttpOpen(L"BattSkyra Update",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.h||!WinHttpSetTimeouts(session.h,3000,4000,5000,6000))return;
    DWORD retries=1;WinHttpSetOption(session.h,WINHTTP_OPTION_CONNECT_RETRIES,&retries,sizeof(retries));
    std::wstring host=L"github.com",path=std::wstring(L"/")+releases::repository+L"/releases/download/"+result.tag+L"/"+asset.name;
    const auto deadline=GetTickCount64()+180000;
    for(int step=0;step<2&&!cancelled();++step){
        Internet conn{WinHttpConnect(session.h,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0)};
        if(!conn.h)return;
        Internet req{WinHttpOpenRequest(conn.h,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};
        DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        if(!req.h||!WinHttpSetOption(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy))||cancelled())return;
        if(!WinHttpSendRequest(req.h,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||cancelled()||!WinHttpReceiveResponse(req.h,nullptr))return;
        DWORD status=0,size=sizeof(status);
        if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr))return;
        if(step==0&&(status==302||status==301||status==307||status==308)){
            wchar_t location[16384]{};size=sizeof(location);
            if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_LOCATION,nullptr,location,&size,nullptr)||!TrustedRedirect(location))return;
            host=L"release-assets.githubusercontent.com";path=std::wstring(location).substr(8+host.size());continue;
        }
        if(status!=200||cancelled())return;
        job.error=L"Не удалось сохранить файл";
        if(!Prepare(job,asset.name))return;
        {
            File output{CreateFileW(job.path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
            if(output.h==INVALID_HANDLE_VALUE)return;
            DWORD total=0;BYTE buffer[32768];
            while(true){
                job.error=L"Ошибка загрузки";
                DWORD got=0,written=0;
                if(cancelled()||GetTickCount64()>deadline||!WinHttpReadData(req.h,buffer,sizeof(buffer),&got))return;
                if(!got)break;
                if(total+got>asset.size)return;
                job.error=L"Не удалось сохранить файл";
                if(!WriteFile(output.h,buffer,got,&written,nullptr)||written!=got)return;
                total+=got;job.progress=(int)(100ULL*total/asset.size);
            }
            if(total!=asset.size||!FlushFileBuffers(output.h))return;
        }
        job.error=L"Файл не прошёл проверку";
        if(cancelled()||!MarkInternet(job.path))return;
        File input{CreateFileW(job.path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        if(input.h==INVALID_HANDLE_VALUE||!Verify(input.h,asset)||(!zip&&!InstallerVersion(job.path,result.tag))||cancelled())return;
        job.error.clear();job.verified=true;return;
    }
}
}
