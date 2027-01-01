#pragma once
#include <windows.h>
#include <atomic>
#include "releases.h"
namespace updater {
// The UI and release checker communicate only on the main window thread.
constexpr UINT CheckNow=WM_APP+14;
constexpr UINT Open=WM_APP+15;
bool Skipped(const std::wstring& tag);
void Show(HWND owner,const releases::Result& result,bool checking,bool dark,bool passive=false);
void Complete(const releases::Result& result);
void Close();
bool Translate(MSG* msg);
struct Download {
    std::atomic<int> progress{0};
    std::atomic<bool> cancel{false},done{false};
    std::wstring dir,path,error;
    bool verified=false,keep=false;
    ~Download();
};
bool Installed();
bool Verify(HANDLE file,const releases::Asset& asset);
bool InstallerVersion(const std::wstring& path,const std::wstring& tag);
bool TrustedRedirect(const std::wstring& url);
void Fetch(Download& job,const releases::Result& release,bool zip);
}
