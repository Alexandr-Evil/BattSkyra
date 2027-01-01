#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <algorithm>
namespace branding {
inline void DrawMark(Gdiplus::Graphics& g,Gdiplus::RectF bounds){
    using namespace Gdiplus;
    auto module=GetModuleHandleW(nullptr);
    auto res=FindResourceW(module,MAKEINTRESOURCEW(2001),MAKEINTRESOURCEW(10));
    if(!res)return;
    auto bytes=static_cast<const BYTE*>(LockResource(LoadResource(module,res)));
    if(!bytes)return;
    auto stream=SHCreateMemStream(bytes,SizeofResource(module,res));
    if(!stream)return;
    {
        Bitmap mark(stream);
        auto state=g.Save();
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        float side=std::min(bounds.Width,bounds.Height);
        g.DrawImage(&mark,RectF(bounds.X+(bounds.Width-side)/2,bounds.Y+(bounds.Height-side)/2,side,side));
        g.Restore(state);
    }
    stream->Release();
}
}
