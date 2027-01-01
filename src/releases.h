#pragma once
#include <array>
#include <string>
namespace releases {
inline constexpr wchar_t version[]=L"0.3.2";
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
struct Result {bool ok=false,preview=false;std::wstring tag;};
Result Select(const std::string& body,bool previews);
Result Check(bool previews);
}
