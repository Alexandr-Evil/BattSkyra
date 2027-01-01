#pragma once
#include <windows.h>
#include <algorithm>
namespace bounds {
struct WindowFit {int dpi,width,height;};
inline WindowFit Settings(int dpi,int workW,int workH,DWORD style){
    RECT frame{};AdjustWindowRectExForDpi(&frame,style,FALSE,0,dpi);
    int fx=frame.right-frame.left,fy=frame.bottom-frame.top;
    int scale=std::max(1,std::min({dpi,(workW-fx-8)*96/822,(workH-fy-8)*96/670}));
    return {scale,MulDiv(822,scale,96)+fx,MulDiv(670,scale,96)+fy};
}
inline int CardDpi(int dpi,int width,int height,int logicalHeight){
    return std::max(1,std::min({dpi,width*96/320,height*96/std::max(1,logicalHeight)}));
}
}
