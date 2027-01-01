// Optional battery-only bridge to https://github.com/Sapd/HeadsetControl
// BattSkyra 0.3.3: fixed executable, validated output, cancellable polling.
#include "../headset_support.h"
#include "../../vendor/json.hpp"
#include <bcrypt.h>
#include <algorithm>
#include <array>
#include <cwchar>

namespace hsc {
namespace {
using json=nlohmann::json;
constexpr char expected[]="7655c4f43206a7e53891e86134d5f5b54009c00ec98fd6d6d7095ed218399c96";
struct Handle {
    HANDLE h=nullptr;
    Handle()=default;
    Handle(const Handle&)=delete;
    ~Handle(){close();}
    void close(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=nullptr;}
};
std::wstring Folder(){
    std::wstring path(32768,0);
    DWORD n=GetModuleFileNameW(nullptr,path.data(),(DWORD)path.size());
    if(!n||n>=path.size())return {};
    path.resize(n);auto last=path.find_last_of(L"\\/");
    return last==path.npos?L"":path.substr(0,last)+L"\\HeadsetControl";
}
bool Verify(HANDLE file){
    LARGE_INTEGER size{};
    if(!GetFileSizeEx(file,&size)||size.QuadPart!=1508864)return false;
    BCRYPT_ALG_HANDLE alg=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    BCRYPT_HASH_HANDLE hash=nullptr;
    bool ok=BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
    BYTE buf[32768],digest[32];DWORD n=0;
    while(ok){
        if(!ReadFile(file,buf,sizeof(buf),&n,nullptr)){ok=false;break;}
        if(!n)break;
        ok=BCryptHashData(hash,buf,n,0)>=0;
    }
    if(ok)ok=BCryptFinishHash(hash,digest,sizeof(digest),0)>=0;
    if(hash)BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg,0);
    const char hex[]="0123456789abcdef";
    if(ok)for(size_t i=0;i<sizeof(digest);++i)
        if(expected[2*i]!=hex[digest[i]>>4]||expected[2*i+1]!=hex[digest[i]&15])return false;
    return ok;
}
unsigned Id(const json& obj,const char* key){
    if(!obj.contains(key)||!obj.at(key).is_string())return 0;
    auto id=obj.at(key).get<std::string>();
    if(id.size()>=2&&id[0]=='0'&&(id[1]=='x'||id[1]=='X'))id.erase(0,2);
    if(id.empty()||id.size()>4||id.find_first_not_of("0123456789abcdefABCDEF")!=id.npos)return 0;
    return (unsigned)std::strtoul(id.c_str(),nullptr,16);
}
Report Parse(const std::string& body,const Claims& claimed){
    auto root=json::parse(body,nullptr,false);
    if(!root.is_object()||!root.contains("devices")||!root["devices"].is_array()||
       root["name"]!="HeadsetControl"||root["version"]!="4.4.0")return {State::Failed};
    Report result{State::Empty};Claims seen;
    for(const auto& d:root["devices"]){
        auto vid=Id(d,"id_vendor"),pid=Id(d,"id_product");
        if(!vid||!pid||!d.contains("battery")||!d["battery"].is_object())continue;
        const auto& battery=d["battery"];
        if(!battery.contains("status"))continue;
        DeviceStatus device;
        device.charging=battery["status"]=="BATTERY_CHARGING";
        if(!device.charging&&battery["status"]!="BATTERY_AVAILABLE")continue;
        if(battery.contains("level")&&battery["level"].is_number_integer()&&battery["level"]>=0&&battery["level"]<=100)
            device.percent=battery["level"].get<int>();
        if(device.percent<0&&!device.charging)continue;
        if(!seen.emplace(vid,pid).second)continue;
        if(claimed.count({vid,pid})){++result.native;continue;}
        wchar_t key[32];swprintf(key,32,L"hsc:%04X:%04X",vid,pid);
        device.key=key;device.vid=(USHORT)vid;device.via=L"HeadsetControl";
        device.kind=DeviceKind::Headset;device.name=L"USB Headset";
        if(d.contains("device")&&d["device"].is_string()){
            auto name=d["device"].get<std::string>();wchar_t wide[160];
            int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),(int)name.size(),wide,160);
            if(n>0)device.name.assign(wide,n);
        }
        result.devices.push_back(std::move(device));
    }
    if(result.native||!result.devices.empty())result.state=State::Ready;
    return result;
}
bool Cancelled(HANDLE a,HANDLE b){return (a&&WaitForSingleObject(a,0)==WAIT_OBJECT_0)||(b&&WaitForSingleObject(b,0)==WAIT_OBJECT_0);}
Report Run(const std::wstring& dir,const Claims& native,HANDLE stop,HANDLE cancel,bool test=false){
    if(dir.empty())return {State::Missing};
    auto exe=dir+L"\\headsetcontrol.exe";
    auto attrs=GetFileAttributesW(dir.c_str());
    if(attrs==INVALID_FILE_ATTRIBUTES)return {State::Missing};
    if(attrs&FILE_ATTRIBUTE_REPARSE_POINT)return {State::Invalid};
    Handle file;
    file.h=CreateFileW(exe.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(file.h==INVALID_HANDLE_VALUE)return {GetLastError()==ERROR_FILE_NOT_FOUND?State::Missing:State::Invalid};
    if(!Verify(file.h))return {State::Invalid};
    if(Cancelled(stop,cancel))return {State::Cancelled};
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};Handle rd,wr,nul;
    if(!CreatePipe(&rd.h,&wr.h,&sa,0)||!SetHandleInformation(rd.h,HANDLE_FLAG_INHERIT,0))return {State::Failed};
    nul.h=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
    if(nul.h==INVALID_HANDLE_VALUE)return {State::Failed};
    STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    si.StartupInfo.hStdOutput=wr.h;si.StartupInfo.hStdInput=si.StartupInfo.hStdError=nul.h;
    SIZE_T bytes=0;InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
    if(!bytes)return {State::Failed};
    std::vector<BYTE> storage(bytes);si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)storage.data();
    if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes))return {State::Failed};
    HANDLE inherit[]={wr.h,nul.h};PROCESS_INFORMATION pi{};
    auto cmd=L"\""+exe+L"\" -b -o json --timeout 1500";
    if(test)cmd+=L" --test-device";
    bool ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherit,sizeof(inherit),nullptr,nullptr)&&
        CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,dir.c_str(),&si.StartupInfo,&pi);
    DeleteProcThreadAttributeList(si.lpAttributeList);wr.close();
    if(!ok)return {State::Failed};
    Handle proc;proc.h=pi.hProcess;CloseHandle(pi.hThread);
    std::string output;auto start=GetTickCount64();
    auto abort=[&](State state){TerminateProcess(proc.h,1);WaitForSingleObject(proc.h,1000);return Report{state};};
    for(;;){
        if(Cancelled(stop,cancel))return abort(State::Cancelled);
        if(GetTickCount64()-start>8000)return abort(State::Timeout);
        DWORD available=0;
        if(!PeekNamedPipe(rd.h,nullptr,0,nullptr,&available,nullptr)&&GetLastError()!=ERROR_BROKEN_PIPE)return abort(State::Failed);
        if(available){
            char buf[4096];DWORD read=0;
            if(output.size()+available>1024*1024||!ReadFile(rd.h,buf,std::min<DWORD>(available,sizeof(buf)),&read,nullptr)||!read)return abort(State::Failed);
            output.append(buf,read);continue;
        }
        if(WaitForSingleObject(proc.h,20)==WAIT_OBJECT_0){
            if(PeekNamedPipe(rd.h,nullptr,0,nullptr,&available,nullptr)&&available)continue;
            DWORD code=0;if(!GetExitCodeProcess(proc.h,&code)||code>1)return {State::Failed};
            return Parse(output,native);
        }
    }
}
}
Report Poll(const Claims& native,HANDLE stop,HANDLE cancel){return Run(Folder(),native,stop,cancel);}
}
