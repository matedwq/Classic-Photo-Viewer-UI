#pragma once
#include <windows.h>
#include "version.hpp"
#include "dialog_style.hpp"
#include <vector>
#include <string>
namespace cpv {
namespace about_detail {
inline constexpr int Name=201,Version=202,Author=203,License=204,Notice=205;
inline constexpr wchar_t copyright_text[]=L"Author: matedwq   \u00b7   MIT License";
inline constexpr wchar_t license_text[]=
    L"MIT License\r\n"
    L"\r\n"
    L"Copyright (c) 2026 matedwq\r\n"
    L"\r\n"
    L"Permission is hereby granted, free of charge, to any person obtaining a copy\r\n"
    L"of this software and associated documentation files (the \"Software\"), to deal\r\n"
    L"in the Software without restriction, including without limitation the rights\r\n"
    L"to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\r\n"
    L"copies of the Software, and to permit persons to whom the Software is\r\n"
    L"furnished to do so, subject to the following conditions:\r\n"
    L"\r\n"
    L"The above copyright notice and this permission notice shall be included in all\r\n"
    L"copies or substantial portions of the Software.\r\n"
    L"\r\n"
    L"THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\r\n"
    L"IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\r\n"
    L"FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\r\n"
    L"AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\r\n"
    L"LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\r\n"
    L"OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\r\n"
    L"SOFTWARE.\r\n"
    L"\r\n"
    L"Third-party notice: libwebp (BSD 3-Clause)\r\n"
    L"\r\n"
    L"Copyright (c) 2010, Google Inc. All rights reserved.\r\n"
    L"\r\n"
    L"Redistribution and use in source and binary forms, with or without\r\n"
    L"modification, are permitted provided that the following conditions are\r\n"
    L"met:\r\n"
    L"\r\n"
    L"  * Redistributions of source code must retain the above copyright\r\n"
    L"    notice, this list of conditions and the following disclaimer.\r\n"
    L"\r\n"
    L"  * Redistributions in binary form must reproduce the above copyright\r\n"
    L"    notice, this list of conditions and the following disclaimer in\r\n"
    L"    the documentation and/or other materials provided with the\r\n"
    L"    distribution.\r\n"
    L"\r\n"
    L"  * Neither the name of Google nor the names of its contributors may\r\n"
    L"    be used to endorse or promote products derived from this software\r\n"
    L"    without specific prior written permission.\r\n"
    L"\r\n"
    L"THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS\r\n"
    L"\"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT\r\n"
    L"LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR\r\n"
    L"A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT\r\n"
    L"HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,\r\n"
    L"SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT\r\n"
    L"LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,\r\n"
    L"DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY\r\n"
    L"THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT\r\n"
    L"(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE\r\n"
    L"OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.\r\n"
    L"\r\n";
inline std::wstring version(){return std::wstring(L"Version ")+version_text+L"   \u00b7   "+build_text;}
struct Context{ui::Layout layout;bool probe{},valid{};};
inline bool arrange(HWND dlg,Context& c,int dpi=0){
    auto& u=c.layout;
    if(!u.apply(dlg,Name,54,dpi))return false;
    u.place(dlg,Version,14,33,450,18);
    u.place(dlg,Author,14,56,450,19);
    u.place(dlg,License,10,81,456,132);
    u.place(dlg,Notice,10,220,322,37);
    u.button(dlg,IDOK,u.right);
    return true;
}
#ifdef CPV_UPDATE_TESTING
inline void (*capture_probe)(HWND)=nullptr;
#endif
inline INT_PTR CALLBACK proc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        auto& c=*reinterpret_cast<Context*>(lp);
        SetWindowLongPtrW(dlg,DWLP_USER,lp);
        if(!arrange(dlg,c)){EndDialog(dlg,-1);return TRUE;}
        // The license remains selectable by the user, but never receives
        // initial keyboard focus or an automatic full-text selection.
        auto edit=GetDlgItem(dlg,License);
        SendMessageW(edit,EM_SETSEL,0,0);
        SendMessageW(edit,EM_SCROLLCARET,0,0);
        SetFocus(GetDlgItem(dlg,IDOK));
        if(c.probe){
            wchar_t title[128]{},v[128]{},author[128]{},text[8192]{};
            GetDlgItemTextW(dlg,Name,title,128);GetDlgItemTextW(dlg,Version,v,128);
            GetDlgItemTextW(dlg,Author,author,128);GetDlgItemTextW(dlg,License,text,8192);
            DWORD start=1,end=2;
            SendMessageW(edit,EM_GETSEL,reinterpret_cast<WPARAM>(&start),reinterpret_cast<LPARAM>(&end));
            c.valid=start==0&&end==0&&GetFocus()==GetDlgItem(dlg,IDOK)&&std::wstring(title)==L"Classic Photo Viewer UI"&&std::wstring(v)==version()&&std::wstring(author)==copyright_text&&
                std::wstring(text).find(L"Copyright (c) 2026 matedwq")!=std::wstring::npos&&
                std::wstring(text).find(L"WITHOUT WARRANTY")!=std::wstring::npos&&
                std::wstring(text).find(L"Copyright (c) 2010, Google Inc.")!=std::wstring::npos&&
                std::wstring(text).find(L"POSSIBILITY OF SUCH DAMAGE.")!=std::wstring::npos&&edit&&
                (GetWindowLongPtrW(edit,GWL_STYLE)&ES_READONLY)&&SendMessageW(dlg,WM_GETICON,ICON_SMALL,0)!=0;
#ifdef CPV_UPDATE_TESTING
            try{if(capture_probe)capture_probe(dlg);}catch(...){c.valid=false;}
#endif
            PostMessageW(dlg,WM_COMMAND,IDOK,0);
        }
        return FALSE; // explicit initial focus already assigned
    }
    if(msg==WM_DRAWITEM)return ui::divider(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));
    if(msg==ui::dpi_changed){PostMessageW(dlg,ui::refresh,0,0);return FALSE;}
    if(msg==ui::refresh){
        auto* c=reinterpret_cast<Context*>(GetWindowLongPtrW(dlg,DWLP_USER));
#ifdef CPV_UPDATE_TESTING
        SetWindowLongPtrW(dlg,DWLP_MSGRESULT,c&&arrange(dlg,*c,static_cast<int>(wp)));return TRUE;
#else
        return c&&arrange(dlg,*c);
#endif
    }
    if(msg==WM_COMMAND&&(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL)){EndDialog(dlg,IDOK);return TRUE;}
    if(msg==WM_CLOSE){EndDialog(dlg,IDCANCEL);return TRUE;}
    return FALSE;
}
}
// Build a standard Win32 dialog in memory (dialog units + Segoe UI).
// No custom theme engine or executable resource dependencies.
inline bool show_about(HWND owner,bool probe=false){
    using namespace about_detail;
    try{
        std::vector<WORD> b;
        auto word=[&](WORD n){b.push_back(n);};
        auto dword=[&](DWORD n){word(static_cast<WORD>(n));word(static_cast<WORD>(n>>16));};
        auto str=[&](const wchar_t* s){while(*s)word(static_cast<WORD>(*s++));word(0);};
        dword(WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_SETFONT|DS_CENTER);
        dword(0);word(7);word(0);word(0);word(272);word(138);
        word(0);word(0);str(L"About Classic Photo Viewer");word(9);str(L"Segoe UI");
        auto item=[&](DWORD style,WORD x,WORD y,WORD w,WORD h,WORD id,WORD cls,const wchar_t* text){
            if(b.size()%2)word(0);
            dword(style|WS_CHILD|WS_VISIBLE);dword(0);
            word(x);word(y);word(w);word(h);word(id);
            word(0xffff);word(cls);str(text);word(0);
        };
        const auto ver=version();
        item(SS_LEFT,0,0,1,1,Name,0x82,L"Classic Photo Viewer UI");
        item(SS_LEFT,0,0,1,1,Version,0x82,ver.c_str());
        item(SS_OWNERDRAW,0,0,1,1,ui::rule_id,0x82,L"");
        item(SS_LEFT,0,0,1,1,Author,0x82,copyright_text);
        item(WS_BORDER|WS_VSCROLL|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY,0,0,1,1,License,0x81,license_text);
        item(SS_LEFT,0,0,1,1,Notice,0x82,L"MIT source; BSD notice above.\r\nOriginal artwork is not relicensed.");
        item(BS_DEFPUSHBUTTON|WS_TABSTOP,0,0,1,1,IDOK,0x80,L"OK");
        Context c;c.probe=probe;
        auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),reinterpret_cast<const DLGTEMPLATE*>(b.data()),owner,proc,reinterpret_cast<LPARAM>(&c));
        return result!=-1&&(!probe||c.valid);
    }catch(...){return false;}
}
}
