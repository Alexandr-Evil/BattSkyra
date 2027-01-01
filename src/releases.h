#pragma once
#include <array>
#include <cstdint>
#include <string>
namespace releases {
inline constexpr wchar_t version[]=L"0.9.1";
inline constexpr wchar_t repository[]=L"Alexandr-Evil/BattSkyra";
using Version=std::array<int,3>;
inline bool Parse(const std::wstring& str,Version& out){
    out={};size_t pos=str.find_first_of(L"vV")==0?1:0;
    for(int i=0;i<3;i++){
        auto start=pos;
        while(pos<str.size()&&str[pos]>=L'0'&&str[pos]<=L'9'){
            if(pos-start>=6)return false;
            out[i]=10*out[i]+int(str[pos++]-L'0');
        }
        if(start==pos||(i<2&&(pos>=str.size()||str[pos++]!=L'.')))return false;
    }
    return pos==str.size();
}
inline bool Newer(const std::wstring& tag){
    Version local{},remote{};
    return Parse(version,local)&&Parse(tag,remote)&&remote>local;
}
inline std::wstring Page(const std::wstring& tag){
    Version parsed{};
    auto base=std::wstring(L"https://github.com/")+repository+L"/releases";
    return Parse(tag,parsed)?base+L"/tag/"+tag:base;
}
inline std::wstring AssetName(const std::wstring& tag,bool zip){
    Version v{};if(!Parse(tag,v))return {};
    std::wstring n=tag.substr(tag[0]==L'v'||tag[0]==L'V'?1:0);
    return zip?L"BattSkyra-"+n+L"-windows-x64.zip":L"BattSkyra-Setup-"+n+L".exe";
}
struct Asset {
    std::wstring name;
    std::string digest;
    uint32_t size=0;
    bool valid()const{return size&&size<=128u*1024*1024&&digest.size()==64&&
        digest.find_first_not_of("0123456789abcdef")==std::string::npos;}
};
struct Result {
    bool ok=false,preview=false;
    std::wstring tag,notes;
    Asset setup,zip;
};
Result Select(const std::string& body,bool previews);
Result Check(bool previews);
}
