#pragma once
#include <array>
#include <string>
namespace releases {
inline constexpr wchar_t version[]=L"0.3.1";
inline bool Valid(const std::wstring& repo){
    auto slash=repo.find(L'/');
    if(slash==0||slash>39||slash+1>=repo.size()||repo.size()-slash>101)return false;
    auto owner=repo.substr(0,slash),name=repo.substr(slash+1);
    const std::wstring allowed=L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
    return owner.find_first_not_of(allowed)==std::wstring::npos&&owner.front()!=L'-'&&owner.back()!=L'-'&&
        name.find_first_not_of(allowed+L"._")==std::wstring::npos&&name!=L"."&&name!=L"..";
}
inline bool Newer(const std::wstring& tag){
    auto parse=[](const std::wstring& str,std::array<int,3>& out){
        size_t pos=str.find_first_of(L"vV")==0?1:0;
        for(int i=0;i<3;i++){
            auto start=pos;
            while(pos<str.size()&&str[pos]>=L'0'&&str[pos]<=L'9'){
                if(pos-start>=6)return false;
                out[i]=10*out[i]+int(str[pos++]-L'0');
            }
            if(start==pos||(i<2&&(pos>=str.size()||str[pos++]!=L'.')))return false;
        }
        return pos==str.size();
    };
    std::array<int,3> local{},remote{};
    return parse(version,local)&&parse(tag,remote)&&remote>local;
}
}
