#include "../src/updater.h"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
    using namespace releases;
    std::string mock=R"([{"tag_name":"v1.0.0","body":"Release notes","draft":false,"prerelease":true,"assets":[{"state":"uploaded","name":"BattSkyra-Setup-1.0.0.exe","size":100,"digest":"sha256:HASH"},{"state":"uploaded","name":"other.zip","size":50,"digest":"sha256:HASH"}]}])";
    while(mock.find("HASH")!=mock.npos)mock.replace(mock.find("HASH"),4,std::string(64,'a'));
    auto v=Select(mock,true);assert(v.ok&&v.preview&&v.notes==L"Release notes"&&v.setup.valid()&&!v.zip.valid());
    assert(Select(mock,false).tag.empty());
    mock.replace(mock.find("aaaa"),1,"g");assert(!Select(mock,true).setup.valid());
    assert(!updater::TrustedRedirect(L"http://release-assets.githubusercontent.com/file"));
    assert(!updater::TrustedRedirect(L"https://release-assets.githubusercontent.com.fake/file"));
    assert(!updater::TrustedRedirect(L"https://release-assets.githubusercontent.com@invalid.com/file"));
    assert(updater::TrustedRedirect(L"https://release-assets.githubusercontent.com/path?test=1"));
    assert(AssetName(L"../x",false).empty());assert(!Newer(version));
    updater::Download cancelled;cancelled.cancel=true;updater::Fetch(cancelled,v,false);assert(!cancelled.verified&&cancelled.path.empty());
    puts("Release selection, strict filenames, digest format, redirects, cancellation: passed");
    if(argc>1&&std::string(argv[1])=="--live"){
        auto live=Check(true);printf("GitHub: %ls setup=%u zip=%u\n",live.tag.c_str(),live.setup.size,live.zip.size);
        assert(live.ok&&live.setup.valid()&&live.zip.valid());
        for(bool zip:{false,true}){
            updater::Download job;updater::Fetch(job,live,zip);
            printf("zip=%d verified=%d progress=%d\n",zip,job.verified,job.progress.load());
            if(!job.verified)return 4;
            auto asset=zip?live.zip:live.setup;
            HANDLE h=CreateFileW(job.path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
            assert(h!=INVALID_HANDLE_VALUE&&updater::Verify(h,asset));
            asset.digest[0]=asset.digest[0]=='0'?'1':'0';assert(!updater::Verify(h,asset));
            assert(!updater::InstallerVersion(job.path,L"v999.0.0"));CloseHandle(h);
        }
        puts("Verified official downloads, incorrect digest and version rejected. No execution.");
    }
}
