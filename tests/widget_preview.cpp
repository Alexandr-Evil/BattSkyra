// Render the production widget layout into PNGs for visual review, without attaching to Explorer.
#include "../src/widget.cpp"
#include <gdiplus.h>
#include <cstdio>
int main() {
    ULONG_PTR token;
    Gdiplus::GdiplusStartupInput startup;
    Gdiplus::GdiplusStartup(&token, &startup, nullptr);
    CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    for (bool light : {true, false}) {
        g_light = light;
        WidgetItem mouse;mouse.kind=DeviceKind::Mouse;mouse.title=L"AJAZZ";mouse.subtitle=L"20%";mouse.percent=20;
        WidgetItem weather;weather.type=WidgetType::Weather;weather.title=L"Екатеринбург";weather.text=L"−19°C";weather.condition=33;weather.subtitle=L"Ясно";
        weather.metrics={{L"Ощущается",L"−23°C"},{L"Ветер",L"1 м/с"},{L"Влажность",L"82%"},{L"Давление",L"754 мм рт. ст."}};
        weather.forecast={{L"05:00",-19,33},{L"06:00",-20,35},{L"07:00",-20,7},{L"08:00",-19,43},{L"09:00",-18,43},{L"10:00",-17,3}};
        weather.source=L"Open-Meteo";weather.observed=L"01.01.2027 04:45";g_items={mouse,weather};
        for(int dpi:{96,144}){
            int width=MulDiv(320,dpi,96),height=MulDiv(CardHeight(),dpi,96);
            Gdiplus::Bitmap card(width,height,PixelFormat32bppRGB);
            {Gdiplus::Graphics g(&card);auto dc=g.GetHDC();DrawCard(dc,dpi,light);g.ReleaseHDC(dc);}
            auto name=std::wstring(L"build/card-")+(light?L"light":L"dark")+std::to_wstring(dpi)+L".png";
            if(card.Save(name.c_str(),&png,nullptr)!=Gdiplus::Ok)return 2;
        }
        for(int dpi:{96,120,144,192}){
            int W=MulDiv(320,dpi,96),H=MulDiv(CardHeight(),dpi,96);
            std::vector<DWORD> reference;
            std::vector<DWORD> comparison((size_t)W*3*H);
            int k=0;
            for(int level:{0,14,35,50,70}){
                if(!card.Render(dpi,light,level))return 6;
                if(level==0)reference.assign(card.pixels,card.pixels+(size_t)W*H);
                int bg=MulDiv(255,100-level,100),solid=0;
                if((card.pixels[W*10+W/2]>>24)!=(DWORD)bg||card.pixels[0]!=0)return 7;
                for(int y=0;y<H;y++)for(int x=0;x<W;x++){
                    auto i=y*W+x;DWORD c=card.pixels[i];int a=c>>24;
                    if(a==255){++solid;if(c!=reference[i])return 8;}
                    if(level==0||level==35||level==70){
                        bool tile=((x/40+y/40)%2)==0;
                        auto mix=[&](int shift,int under){return (((c>>shift)&255)+((255-a)*under+127)/255)<<shift;};
                        comparison[(y*3+k)*W+x]=0xff000000u|mix(16,tile?57:100)|mix(8,tile?84:126)|mix(0,tile?125:166);
                    }
                }
                if(level>0&&solid<500)return 9;
                if(level==0||level==35||level==70)++k;
            }
            if(dpi==96&&!light){
                Gdiplus::Bitmap samples(W*3,H,W*12,PixelFormat32bppARGB,(BYTE*)comparison.data());
                if(samples.Save(L"build/transparency.png",&png,nullptr)!=Gdiplus::Ok)return 10;
            }
        }
        puts("Per-pixel alpha, opaque foreground and rounded corners passed at four DPI levels");
        g_items.clear();
        int index=0;
        const int percent[]={80,50,62,100,94};
        for (auto kind : {DeviceKind::Headset, DeviceKind::Mouse, DeviceKind::Keyboard, DeviceKind::Keyboard, DeviceKind::Gamepad}) {
            WidgetItem item{}; item.kind = kind; item.percent = percent[index++];
            g_items.push_back(item);
        }
        int w; auto pieces = Layout(w,g_items,96,light,CLR_INVALID);
        Canvas canvas(w, 40);
        int x = Px(8);
        for (auto& p : pieces) { canvas.Draw(p.m, x, (40-p.m.h)/2, p.color, p.alpha); x += p.m.w + p.gapAfter; }
        // Composite the premultiplied pixels over the taskbar shade.
        const int bg = light ? 238 : 32;
        for (auto& p : canvas.px) {
            int inv = 255-(p>>24);
            int r = ((p>>16)&255) + bg*inv/255;
            int g = ((p>>8)&255) + bg*inv/255;
            int b = (p&255) + bg*inv/255;
            p = 0xFF000000u | (r<<16) | (g<<8) | b;
        }
        Gdiplus::Bitmap bitmap(w, 40, w*4, PixelFormat32bppARGB, (BYTE*)canvas.px.data());
        auto result = bitmap.Save(light ? L"build/widget-light.png" : L"build/widget-dark.png", &png, nullptr);
        if (result != Gdiplus::Ok) return 1;
    }
    WNDCLASSW wc{};wc.lpfnWndProc=CardProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=kTipClass;
    RegisterClassW(&wc);
    g_tip=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,kTipClass,L"",WS_POPUP,-4000,-4000,320,300,nullptr,nullptr,wc.hInstance,nullptr);
    if(!g_tip)return 3;
    for(int level:{0,14,35,50,70}){
      widget::SetCardTransparency(level);
      if(!RenderCard()||!ApplyCardAlpha(g_tip))return 11;
      for(int target:{255,0}){
        FadeTo(target);fadeStart=GetTickCount64()-60;FadeStep(g_tip);
        if(opacity<=0||opacity>=255)return 4;
        fadeStart=GetTickCount64()-200;FadeStep(g_tip);
        if(opacity!=target||!ApplyCardAlpha(g_tip))return 5;
      }
    }
    DestroyWindow(g_tip);g_tip=nullptr;
    puts("Layered popup alpha transitions passed");
    Gdiplus::GdiplusShutdown(token);
    puts("Rendered production widget layout for light and dark themes at 96 DPI.");
}
