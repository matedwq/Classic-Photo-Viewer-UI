#pragma once
#include "dialog_style.hpp"
#include "window_icon_checks.hpp"
#include <array>
#include <cstdio>
#include <string>

namespace cpv::dialog_test {
template<class Reflow,class Check>
void matrix(HWND dialog,int heading,int primary,Reflow reflow,Check verify){
    verify(ui::fitGrid(96,150,3840,2100,476,260)==144,"Windows text scaling");
    for(int width:{1920,3840,7680,15360})for(int scale:{100,150,225}){
        int height=width*9/16-80;
        int grid=ui::fitGrid(480,scale,width,height,476,260);
        verify(grid>0&&MulDiv(476,grid,96)<=width&&MulDiv(260,grid,96)<=height,"work area fit");
    }
    const int initial=ui::dpi_for(dialog);
    for(int dpi:{96,120,144,168,192,240,288,384,480,initial}){
        int current=0;
        const auto check=[&](bool condition,const char* message){
            if(!condition)std::fprintf(stderr,"Native dialog failure: heading=%d control=%d dpi=%d %s\n",heading,current,dpi,message);
            verify(condition,message);
        };
        auto px=[=](int v){return MulDiv(v,dpi,96);};
        check(reflow(dpi),"apply dialog grid");
        check(icon_test::pair(dialog,dpi),"both title icons match DPI");
        const auto smallHandle=icon_test::get(dialog,ICON_SMALL),largeHandle=icon_test::get(dialog,ICON_BIG);
        check(reflow(dpi) && icon_test::get(dialog,ICON_SMALL)==smallHandle &&
              icon_test::get(dialog,ICON_BIG)==largeHandle,"reuse both icon handles on unchanged grid");
        RECT client{};GetClientRect(dialog,&client);
        check(client.right==px(476)&&client.bottom==px(260),"dialog client dimensions");
        std::array<RECT,32> active{};
        size_t count=0;
        for(auto h=GetWindow(dialog,GW_CHILD);h;h=GetWindow(h,GW_HWNDNEXT)){
            const auto style=GetWindowLongPtrW(h,GWL_STYLE);
            if(!(style&WS_VISIBLE))continue;
            const int id=GetDlgCtrlID(h);current=id;
            RECT r{};GetWindowRect(h,&r);MapWindowPoints(nullptr,dialog,reinterpret_cast<POINT*>(&r),2);
            check(r.left>=0&&r.top>=0&&r.right<=client.right&&r.bottom<=client.bottom&&r.right>r.left&&r.bottom>r.top,"child in client bounds");
            for(size_t i=0;i<count;++i){RECT overlap{};check(!IntersectRect(&overlap,&r,&active[i]),"no overlapping controls");}
            check(count<active.size(),"bounded control count");
            active[count++]=r;
            if(id==ui::rule_id){check(r.bottom-r.top==px(1)&&r.left==px(10),"one thin inset divider");continue;}
            wchar_t cls[32]{};GetClassNameW(h,cls,32);
            if(lstrcmpiW(cls,L"Button")==0&&((style&BS_TYPEMASK)==BS_PUSHBUTTON||(style&BS_TYPEMASK)==BS_DEFPUSHBUTTON))
                check(r.right-r.left==px(124)&&r.bottom-r.top==px(25),"common push button dimensions");
            if(id==heading||id==primary){
                LOGFONTW f{};auto font=reinterpret_cast<HFONT>(SendMessageW(h,WM_GETFONT,0,0));
                check(GetObjectW(font,sizeof(f),&f)&&std::wstring(f.lfFaceName)==L"Segoe UI"&&f.lfHeight==-MulDiv(9,dpi,72)&&
                    f.lfWeight==(id==heading?FW_BOLD:FW_NORMAL),"Segoe UI metrics and weight");
            }
        }
        check(count>4&&GetDlgItem(dialog,ui::rule_id),"dialog populated");
    }
}
}
