#pragma once
#include "scientific_pair.hpp"
#include <windows.h>
#include <commctrl.h>
#include "dialog_style.hpp"
#include "read_only_input.hpp"
#include "image_properties.hpp"
#include <algorithm>
#include <stdexcept>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>
namespace cpv {
struct InspectionTarget {
    std::filesystem::path path;
    FileSnapshot snapshot;
    unsigned width{},height{};
};
namespace inspection_detail {
inline constexpr int Status=301,Rows=302,Value=303,CopyValue=304,CopyAll=305,Columns=306,Heading=307,CopyFirst=310;
inline constexpr UINT_PTR Poll=1;
struct Row {std::wstring text,value,label;bool group{};};
struct Result {
    std::vector<Row> rows;
    std::wstring all,error;
};
inline std::wstring wide(std::string_view s){
    if(s.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(n<=0)throw std::runtime_error("invalid UTF-8");
    std::wstring out(n,L'\0');
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),out.data(),n)!=n)
        throw std::runtime_error("UTF-8 conversion");
    return out;
}
inline std::string utf8(const std::filesystem::path& p){
    auto s=p.u8string();return std::string(s.begin(),s.end());
}
inline std::string utc(std::uint64_t v){
    if(!v)return {};
    FILETIME ft{static_cast<DWORD>(v),static_cast<DWORD>(v>>32)};
    SYSTEMTIME st{};if(!FileTimeToSystemTime(&ft,&st))return {};
    char text[48]{};
    std::snprintf(text,sizeof(text),"%04u-%02u-%02u %02u:%02u:%02u UTC",
        unsigned(st.wYear),unsigned(st.wMonth),unsigned(st.wDay),
        unsigned(st.wHour),unsigned(st.wMinute),unsigned(st.wSecond));
    return text;
}
inline void append(Result& out,std::wstring label,std::wstring value){
    auto text=label+L": "+value;
    out.rows.push_back({text,std::move(value),std::move(label),false});
    out.all+=text+L"\r\n";
}
#ifdef CPV_VISUAL_PROBE
// Test-only controls, absent in the shipping viewer.
struct DialogProbe {
    bool copy{},cancel{},expectError{};
    std::wstring all;
    std::string diagnostics;
    unsigned rowCount{},polls{},dpi{};
    std::uint64_t elapsedMs{};
};
inline DialogProbe* activeProbe=nullptr; // GUI thread only, scoped by caller
#endif
struct Job {
    std::stop_source stop;
    std::atomic<bool> done{false};
    std::atomic<std::uint64_t> progress{0};
    Result result;
#ifdef CPV_VISUAL_PROBE
    bool holdForCancel{};
    std::atomic<bool> checkpoint{false};
#endif
};
inline std::weak_ptr<Job> previousJob; // UI thread only; no HWND in worker.
inline void run(const std::shared_ptr<Job>& job,const InspectionTarget& target,bool checksums) noexcept{
    Result out;
    try{
        auto token=job->stop.get_token();
        if(checksums){
            auto r=checksum_file(target.path,target.snapshot,token,[&](auto n,auto){
                job->progress.store(n,std::memory_order_relaxed);
#ifdef CPV_VISUAL_PROBE
                if(job->holdForCancel&&n>0){
                    job->checkpoint.store(true,std::memory_order_release);
                    while(!token.stop_requested())std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
#endif
                return !token.stop_requested();
            });
            if(r.status==ChecksumStatus::success&&r.values){
                const auto& v=*r.values;
                out.all=L"File name: "+target.path.filename().wstring()+L"\r\n";
                append(out,L"CRC32",wide(v.crc32));append(out,L"MD5",wide(v.md5));
                append(out,L"SHA1",wide(v.sha1));append(out,L"SHA256",wide(v.sha256));append(out,L"SHA512",wide(v.sha512));
            }else out.error=r.status==ChecksumStatus::source_changed?L"The source file has changed. Reopen it to inspect the new version.":
                r.status==ChecksumStatus::cancelled?L"Cancelled.":L"Unable to read the source file.";
        }else{
            if(snapshot_file(target.path)!=target.snapshot)throw std::runtime_error("source changed");
            FileSnapshot actual;
            auto bytes=read_image_bytes(target.path,image_input_limit,&actual);
            if(actual!=target.snapshot||token.stop_requested())throw std::runtime_error("source changed or cancelled");
            PropertyFile file{utf8(target.path.filename()),utf8(target.path),utf8(target.path.extension()),
                utc(actual.created),utc(actual.modified),actual.size};
            science::resolve_pair(target.path,bytes,[](const auto& path){return read_image_bytes(path,image_input_limit);});
            auto properties=inspect_image_properties(bytes,file,target.width,target.height);
            if(snapshot_file(target.path)!=target.snapshot||token.stop_requested())throw std::runtime_error("source changed or cancelled");
            out.all=wide(properties.copy_all());
            for(const auto& section:properties.sections()){
                out.rows.push_back({wide(section.label),{},wide(section.label),true});
                for(const auto& row:section.rows)out.rows.push_back({wide(row.label+": "+row.value),wide(row.value),wide(row.label),false});
            }
        }
        if(token.stop_requested()){out={};out.error=L"Cancelled.";}
    }catch(...){out={};out.error=L"Unable to inspect this source. It may have changed or become inaccessible; reopen the image.";}
    job->result=std::move(out);
    job->done.store(true,std::memory_order_release);
}
inline bool clipboard(HWND owner,const std::wstring& text){
    if(text.empty())return false;
    auto memory=GlobalAlloc(GMEM_MOVEABLE,(text.size()+1)*sizeof(wchar_t));
    if(!memory)return false;
    auto ptr=GlobalLock(memory);
    if(!ptr){GlobalFree(memory);return false;}
    std::memcpy(ptr,text.c_str(),(text.size()+1)*sizeof(wchar_t));GlobalUnlock(memory);
    if(!OpenClipboard(owner)){GlobalFree(memory);return false;}
    const bool ok=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,memory)!=nullptr;
    CloseClipboard();if(!ok)GlobalFree(memory);return ok;
}
#ifdef CPV_VISUAL_PROBE
inline bool clipboard_equals(HWND dlg,const std::wstring& expected){
    if(!OpenClipboard(dlg))return false;
    auto h=GetClipboardData(CF_UNICODETEXT);
    auto ptr=h?static_cast<const wchar_t*>(GlobalLock(h)):nullptr;
    const bool ok=ptr&&GlobalSize(h)>=(expected.size()+1)*sizeof(wchar_t)&&
        std::memcmp(ptr,expected.c_str(),(expected.size()+1)*sizeof(wchar_t))==0;
    if(ptr)GlobalUnlock(h);CloseClipboard();return ok;
}
#endif
struct Context {
    InspectionTarget target;
    bool checksums{},probe{},valid{},published{};
    std::shared_ptr<Job> job;
    std::chrono::steady_clock::time_point started;
    int dpi{96},line{16},row{18},maxGlyph{9},column{0},copyWidth{0};
    bool sizing{};
    int wheelRemainder{};
    HFONT bold{};
    HICON titleSmall{},titleLarge{};
    int titleDpi{};
    int checksumRow{};
    std::vector<std::vector<std::wstring>> checksumLines;
};
inline int px(const Context& c,int n){return MulDiv(n,c.dpi,96);}
inline HICON inspection_icon(bool checksums,int w,int h){
    if(w<=0||h<=0||w>256||h>256)return nullptr;
    using S=controls::Symbol;
    const auto id=checksums?(w>80?S::checksumsLarge:S::checksums):(w>80?S::photoLarge:S::properties);
    const Image* source=nullptr;
    try { source=&ui::glyph(id,MulDiv(w,96,controls::side(id))); }
    catch(...) { return nullptr; }
    BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    // CreateIconIndirect takes a premultiplied BGRA DIB.
    void* bits=nullptr;
    auto color=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!color||!bits){if(color)DeleteObject(color);return nullptr;}
    auto pixels=static_cast<unsigned char*>(bits);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const auto a=source->pixels.data()+4*((y*source->height/h)*source->width+x*source->width/w);
        auto b=pixels+4*(y*w+x);
        for(int i=0;i<3;++i)b[i]=static_cast<unsigned char>((a[i]*a[3]+127)/255);
        b[3]=a[3];
    }
    // A fully cleared AND mask is conventional for 32-bit alpha icons.
    std::vector<BYTE> zeros(static_cast<std::size_t>(((w+15)/16)*2)*h,0);
    auto mask=CreateBitmap(w,h,1,1,zeros.data());
    ICONINFO ii{};ii.fIcon=TRUE;ii.hbmColor=color;ii.hbmMask=mask;
    auto icon=mask?CreateIconIndirect(&ii):nullptr;
    if(mask)DeleteObject(mask);DeleteObject(color);
    return icon;
}
inline void set_inspection_icons(HWND dlg,Context& c){
    if(c.titleDpi==c.dpi && c.titleSmall && c.titleLarge)return;
    const auto previousSmall=c.titleSmall,previousLarge=c.titleLarge;
    c.titleSmall=inspection_icon(c.checksums,px(c,16),px(c,16));
    c.titleLarge=inspection_icon(c.checksums,px(c,32),px(c,32));
    if(c.titleSmall)SendMessageW(dlg,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(c.titleSmall));
    if(c.titleLarge)SendMessageW(dlg,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(c.titleLarge));
    c.titleDpi=c.titleSmall && c.titleLarge?c.dpi:0;
    if(!c.titleSmall)c.titleSmall=previousSmall;else if(previousSmall)DestroyIcon(previousSmall);
    if(!c.titleLarge)c.titleLarge=previousLarge;else if(previousLarge)DestroyIcon(previousLarge);
}
inline void metrics(HWND dlg,Context& c){
    auto dc=GetDC(dlg);if(!dc)return;
    c.dpi=ui::dpi_for(dlg);
    auto font=reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0));
    auto old=font?SelectObject(dc,font):nullptr;
    TEXTMETRICW tm{};if(GetTextMetricsW(dc,&tm))c.line=tm.tmHeight;
    c.row=c.line+std::max(1,px(c,2));
    c.maxGlyph=1;
    for(wchar_t ch:std::wstring(L"0123456789abcdefABCDEF")){
        SIZE s{};if(GetTextExtentPoint32W(dc,&ch,1,&s))c.maxGlyph=std::max(c.maxGlyph,int(s.cx));
    }
    if(old)SelectObject(dc,old);
    ReleaseDC(dlg,dc);
    LOGFONTW lf{};
    if(font&&GetObjectW(font,sizeof(lf),&lf)){lf.lfWeight=FW_BOLD;c.bold=CreateFontIndirectW(&lf);}
    c.copyWidth=px(c,30);
}
inline int chars_per_line(const Context& c,int w){
    return std::max(1,(w-c.column-c.copyWidth-px(c,12))/std::max(1,c.maxGlyph));
}
// Wrap using actual Segoe UI extents; reserve the tallest digest height for every row.
inline void prepare_checksum_rows(HWND dlg,Context& c,int w){
    c.checksumLines.clear();c.checksumRow=c.row;
    const int available=std::max(1,w-c.column-c.copyWidth-px(c,12));
    auto dc=GetDC(dlg);
    auto font=reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0));
    auto old=dc&&font?SelectObject(dc,font):nullptr;
    for(const auto& row:c.job->result.rows){
        std::vector<std::wstring> lines;
        for(std::size_t pos=0;pos<row.value.size();){
            const auto remain=row.value.size()-pos;
            int count=0;SIZE measured{};
            if(!dc||!GetTextExtentExPointW(dc,row.value.data()+pos,static_cast<int>(remain),available,&count,nullptr,&measured))
                count=chars_per_line(c,w);
            const auto take=std::min(remain,static_cast<std::size_t>(std::max(1,count)));
            lines.push_back(row.value.substr(pos,take));pos+=take;
        }
        if(lines.empty())lines.emplace_back();
        c.checksumRow=std::max(c.checksumRow,static_cast<int>(lines.size())*c.row);
        c.checksumLines.push_back(std::move(lines));
    }
    if(old)SelectObject(dc,old);
    if(dc)ReleaseDC(dlg,dc);
}
inline int row_height(const Context& c,const Row& row,int){
    return c.checksums&&!row.group?std::max(c.row,c.checksumRow):c.row;
}
inline void fill(HDC dc,RECT r,COLORREF color){
    HBRUSH brush=CreateSolidBrush(color);if(brush){FillRect(dc,&r,brush);DeleteObject(brush);}
}
inline void text(HDC dc,RECT r,const std::wstring& s,COLORREF color,UINT flags=DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX){
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,s.c_str(),static_cast<int>(s.size()),&r,flags);
}
inline void gridline(HDC dc,RECT r){fill(dc,r,RGB(208,208,208));}
// Flat Windows 10-like reference button: fine grey border, two rounded overlapping sheets.
inline void draw_copy_icon(Context& c,const DRAWITEMSTRUCT& d){
    ui::draw_copy(d,c.dpi);
}
inline void draw_status(HWND dlg,Context& c,const DRAWITEMSTRUCT& d){
    auto r=d.rcItem;auto dc=d.hDC;
    FillRect(dc,&r,GetSysColorBrush(COLOR_BTNFACE));
    wchar_t label[512]{};GetWindowTextW(d.hwndItem,label,512);
    if(c.checksums&&std::wstring_view(label)==L"Calculation complete"){
        const int n=px(c,12),x=r.left+1,y=(r.top+r.bottom-n)/2;
        ui::drawSymbol(dc,controls::Symbol::done,c.dpi,x,y,n,GetSysColor(COLOR_BTNFACE),RGB(42,101,151));
        r.left+=n+px(c,5);
    }
    auto font=reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0));auto old=font?SelectObject(dc,font):nullptr;
    text(dc,r,label,GetSysColor(COLOR_BTNTEXT));
    if(old)SelectObject(dc,old);
}
inline void draw_row(HWND dlg,Context& c,const DRAWITEMSTRUCT& d){
    const auto r=d.rcItem;auto dc=d.hDC;
    auto font=reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0));
    auto old=font?SelectObject(dc,font):nullptr;
    if(d.CtlID==Heading||d.CtlID==Columns){
        fill(dc,r,d.CtlID==Heading?RGB(240,240,240):RGB(233,233,233));
        auto a=r;a.left+=px(c,6);a.right-=px(c,4);
        if(d.CtlID==Heading&&c.bold)SelectObject(dc,c.bold);
        if(d.CtlID==Heading)text(dc,a,L"Checksums — "+c.target.path.filename().wstring(),RGB(34,34,34));
        else{
            const int x=r.left+c.column;
            auto b=a;b.right=x-px(c,3);text(dc,b,c.checksums?L"Algorithm":L"Property",RGB(34,34,34));
            b=a;b.left=x+px(c,6);if(c.checksums)b.right-=c.copyWidth;
            text(dc,b,c.checksums?L"Checksum":L"Value",RGB(34,34,34));
            gridline(dc,{x,r.top,x+1,r.bottom});
            if(c.checksums)gridline(dc,{r.right-c.copyWidth,r.top,r.right-c.copyWidth+1,r.bottom});
        }
        gridline(dc,{r.left,r.bottom-1,r.right,r.bottom});
    }else if(d.CtlID==Rows&&c.published&&c.job&&d.itemID<c.job->result.rows.size()){
        const auto& row=c.job->result.rows[d.itemID];
        const bool selected=!c.checksums&&(d.itemState&ODS_SELECTED)&&!row.group;
        fill(dc,r,row.group?RGB(204,225,245):selected?RGB(180,216,247):d.itemID%2?RGB(243,245,248):RGB(255,255,255));
        auto a=r;a.left+=px(c,6);a.right-=px(c,4);
        if(row.group){if(c.bold)SelectObject(dc,c.bold);text(dc,a,row.label,RGB(23,75,131));}
        else{
            const int x=r.left+c.column;
            auto b=a;b.right=x-px(c,3);
            if(c.checksums&&c.bold)SelectObject(dc,c.bold);
            text(dc,b,row.label,RGB(34,34,34));
            if(font)SelectObject(dc,font);
            b=a;b.left=x+px(c,6);
            if(c.checksums){
                const int right=r.right-c.copyWidth;
                b.right=right-px(c,4);
                if(d.itemID<c.checksumLines.size()){
                    const auto& lines=c.checksumLines[d.itemID];
                    b.top=r.top+(r.bottom-r.top-static_cast<int>(lines.size())*c.row)/2;
                    b.bottom=b.top+c.row;
                    for(const auto& line:lines){
                        text(dc,b,line,RGB(17,17,17),DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER);
                        b.top+=c.row;b.bottom+=c.row;
                    }
                }
                gridline(dc,{right,r.top,right+1,r.bottom});
            }else text(dc,b,row.value,RGB(17,17,17));
            gridline(dc,{x,r.top,x+1,r.bottom});
        }
        gridline(dc,{r.left,r.bottom-1,r.right,r.bottom});
        if(selected&&(d.itemState&ODS_FOCUS))DrawFocusRect(dc,&r);
    }else fill(dc,r,RGB(255,255,255));
    if(old)SelectObject(dc,old);
}
// Properties uses uniform rows. Keep the top row independent of the
// selection, including when the focused button forwards a wheel message.
inline void scroll_properties(HWND list,Context& c,int delta){
    if(!c.published||!delta)return;
    UINT lines=3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0);
    if(!lines){c.wheelRemainder=0;return;}
    c.wheelRemainder+=delta;
    const int ticks=c.wheelRemainder/WHEEL_DELTA;
    c.wheelRemainder%=WHEEL_DELTA;
    if(!ticks)return;
    RECT client{};GetClientRect(list,&client);
    const int page=std::max(1,static_cast<int>(client.bottom)/c.row);
    const int step=static_cast<int>(std::min(lines,static_cast<UINT>(page)));
    const int count=static_cast<int>(SendMessageW(list,LB_GETCOUNT,0,0));
    const int top=static_cast<int>(SendMessageW(list,LB_GETTOPINDEX,0,0));
    const int next=std::clamp(top-ticks*step,0,std::max(0,count-page));
    if(next==top)return;
    // One position change and one deferred paint per message. Do not let
    // the native variable-height scrolling code shift pixels for each line.
    SendMessageW(list,WM_SETREDRAW,FALSE,0);
    SendMessageW(list,LB_SETTOPINDEX,next,0);
    SendMessageW(list,WM_SETREDRAW,TRUE,0);
    RedrawWindow(list,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_ERASE);
}
inline LRESULT CALLBACK properties_list(HWND list,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
    if(msg==WM_MOUSEWHEEL){
        scroll_properties(list,*reinterpret_cast<Context*>(data),GET_WHEEL_DELTA_WPARAM(wp));
        return 0;
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(list,properties_list,id);
    return DefSubclassProc(list,msg,wp,lp);
}
inline void layout(HWND dlg,Context& c){
    if(c.sizing||!GetDlgItem(dlg,Columns))return;
    c.sizing=true;
    RECT b{};GetClientRect(dlg,&b);
    const int w=b.right,h=b.bottom,m=px(c,10),gap=px(c,6),btnH=px(c,25),btnW=px(c,94);
    const int tableW=std::max(1,w-2*m);
    const int top=m+(c.checksums?c.row:0);
    const int bottom=h-m-btnH-gap-c.row-gap;
    const int listTop=top+c.row;
    auto move=[&](int id,int x,int y,int cw,int ch){if(auto child=GetDlgItem(dlg,id))MoveWindow(child,x,y,std::max(1,cw),std::max(1,ch),TRUE);};
    auto list=GetDlgItem(dlg,Rows);
    // A fixed-height list may gain a vertical scrollbar when its font
    // changes. Set the final height before inserting rows or measuring
    // the client width used by both the header and the data columns.
    if(!c.checksums&&SendMessageW(list,LB_GETITEMHEIGHT,0,0)!=c.row)
        SendMessageW(list,LB_SETITEMHEIGHT,0,c.row);
    move(Rows,m,listTop,tableW,std::max(1,bottom-listTop));
    RECT lr{};GetClientRect(list,&lr);
    const int usable=std::max(1,int(lr.right));
    c.column=usable*(c.checksums?21:43)/100;
    move(Heading,m,m,usable,c.row);
    move(Columns,m,top,usable,c.row);
    move(Status,m,h-m-btnH-gap-c.row,tableW,c.row);
    move(IDCANCEL,w-m-btnW,h-m-btnH,btnW,btnH);
    move(CopyAll,w-m-2*btnW-gap,h-m-btnH,btnW,btnH);
    if(!c.checksums)move(CopyValue,w-m-3*btnW-2*gap,h-m-btnH,btnW,btnH);
    if(c.published&&c.job){
        SendMessageW(list,WM_SETREDRAW,FALSE,0);
        const auto& rows=c.job->result.rows;
        if(c.checksums){
            prepare_checksum_rows(dlg,c,usable);
            for(std::size_t i=0;i<rows.size();++i)SendMessageW(list,LB_SETITEMHEIGHT,i,row_height(c,rows[i],usable));
        }
        SendMessageW(list,WM_SETREDRAW,TRUE,0);
        if(c.checksums){
            for(int i=0;i<5;++i){
                auto button=GetDlgItem(dlg,CopyFirst+i);RECT rr{};
                const bool ok=button&&SendMessageW(list,LB_GETITEMRECT,i,reinterpret_cast<LPARAM>(&rr))!=LB_ERR;
                if(ok){
                    MapWindowPoints(list,dlg,reinterpret_cast<POINT*>(&rr),2);
                    const int ch=std::max(1,c.row-px(c,2));
                    SetWindowPos(button,HWND_TOP,rr.right-c.copyWidth+px(c,3),rr.top+(rr.bottom-rr.top-ch)/2,c.copyWidth-px(c,6),ch,SWP_NOACTIVATE|SWP_SHOWWINDOW);
                }
            }
        }
        InvalidateRect(list,nullptr,TRUE);
    }
    InvalidateRect(GetDlgItem(dlg,Columns),nullptr,TRUE);
    c.sizing=false;
}
inline void selection(HWND dlg,Context& c){
    const auto i=SendDlgItemMessageW(dlg,Rows,LB_GETCURSEL,0,0);
    const std::wstring* value=nullptr;
    if(c.published&&i>=0&&static_cast<std::size_t>(i)<c.job->result.rows.size()){
        const auto& row=c.job->result.rows[static_cast<std::size_t>(i)];
        if(!row.group)value=&row.value;
        else SendDlgItemMessageW(dlg,Rows,LB_SETCURSEL,static_cast<WPARAM>(-1),0);
    }
    if(!c.checksums){
        EnableWindow(GetDlgItem(dlg,CopyValue),value&&!value->empty());
    }
}
inline bool publish(HWND dlg,Context& c){
    const auto& r=c.job->result;
    if(!r.error.empty()){SetDlgItemTextW(dlg,Status,r.error.c_str());return false;}
    auto list=GetDlgItem(dlg,Rows);
    SendMessageW(list,WM_SETREDRAW,FALSE,0);
    bool ok=true;
    for(const auto& row:r.rows)if(SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(row.text.c_str()))<0){ok=false;break;}
    SendMessageW(list,WM_SETREDRAW,TRUE,0);
    if(!ok){SendMessageW(list,LB_RESETCONTENT,0,0);SetDlgItemTextW(dlg,Status,L"Unable to display inspection results.");return false;}
    SendMessageW(list,LB_SETCURSEL,static_cast<WPARAM>(-1),0);
    SetDlgItemTextW(dlg,Status,c.checksums?L"Calculation complete":L"Complete.");
    InvalidateRect(GetDlgItem(dlg,Status),nullptr,TRUE);
    if(!c.checksums)ShowWindow(GetDlgItem(dlg,Status),SW_HIDE);
    c.published=true;EnableWindow(GetDlgItem(dlg,CopyAll),TRUE);
    if(c.checksums)for(int i=0;i<5;++i)EnableWindow(GetDlgItem(dlg,CopyFirst+i),TRUE);
    layout(dlg,c);selection(dlg,c);
    return true;
}
#ifdef CPV_VISUAL_PROBE
inline bool wheel_probe(HWND dlg,HWND list,int row){
    // Exercise a short viewport even on the smoke probe's minimal BMP.
    const auto count=SendMessageW(list,LB_GETCOUNT,0,0);
    if(count<5)return false;
    RECT original{};GetWindowRect(list,&original);
    auto resize=[&](int height){SetWindowPos(list,nullptr,0,0,original.right-original.left,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);};
    resize(3*row+row/2);
    RECT frame{};GetWindowRect(list,&frame);
    const auto selected=SendMessageW(list,LB_GETCURSEL,0,0);
    SendMessageW(list,LB_SETCURSEL,count-1,0);
    SendMessageW(list,LB_SETTOPINDEX,0,0);
    auto top=[&]{return SendMessageW(list,LB_GETTOPINDEX,0,0);};
    auto wheel=[](HWND h,int delta){SendMessageW(h,WM_MOUSEWHEEL,MAKEWPARAM(0,static_cast<WORD>(delta)),0);};
    UINT lines=3;SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0);
    wheel(list,-60);
    bool stable=top()==0;
    wheel(dlg,-60);
    stable=stable&&(lines?top()>0:top()==0);
    for(int delta:{-120,120}){
        for(LRESULT n=0;n<=count;++n){
            const auto old=top();wheel(delta<0?list:dlg,delta);UpdateWindow(list);
            const auto now=top();
            RECT after{};GetWindowRect(list,&after);
            stable=stable&&EqualRect(&frame,&after)&&(delta<0?now>=old:now<=old)
                &&SendMessageW(list,LB_GETCURSEL,0,0)==count-1;
            if(old==now)break;
        }
        const auto edge=top();wheel(list,delta);stable=stable&&top()==edge;
    }
    stable=stable&&top()==0;
    resize(original.bottom-original.top);
    SendMessageW(list,LB_SETCURSEL,selected,0);
    return stable;
}
inline bool icon_installed(HWND dlg,Context& c){
    if(!c.titleSmall||!c.titleLarge||
        reinterpret_cast<HICON>(SendMessageW(dlg,WM_GETICON,ICON_SMALL,0))!=c.titleSmall||
        reinterpret_cast<HICON>(SendMessageW(dlg,WM_GETICON,ICON_BIG,0))!=c.titleLarge)return false;
    ICONINFO ii{};if(!GetIconInfo(c.titleSmall,&ii))return false;
    BITMAP bm{};const bool ok=ii.fIcon&&ii.hbmColor&&GetObjectW(ii.hbmColor,sizeof(bm),&bm)!=0&&
        bm.bmWidth==px(c,16)&&bm.bmHeight==px(c,16);
    if(ii.hbmColor)DeleteObject(ii.hbmColor);if(ii.hbmMask)DeleteObject(ii.hbmMask);
    return ok;
}
inline bool copy_visual_ok(HWND dlg,HWND button,DialogProbe& probe){
    if(!button||(GetWindowLongPtrW(button,GWL_STYLE)&BS_TYPEMASK)!=BS_OWNERDRAW){probe.diagnostics+=" copyStyle=0";return false;}
    RECT r{};GetClientRect(button,&r);if(r.right<8||r.bottom<8){probe.diagnostics+=" copySize=0";return false;}
    // A 32-bit DIB avoids display-format quantization in the independent pixel checks.
    BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=r.right;bi.bmiHeader.biHeight=-r.bottom;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;
    auto mem=CreateCompatibleDC(nullptr);auto bmp=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
    bool ok=false;
    if(mem&&bmp&&pixels){
        auto old=SelectObject(mem,bmp);
        DRAWITEMSTRUCT di{};di.CtlType=ODT_BUTTON;di.CtlID=static_cast<UINT>(GetDlgCtrlID(button));
        di.itemAction=ODA_DRAWENTIRE;di.hwndItem=button;di.hDC=mem;di.rcItem=r;
        bool states=true;
        for(UINT state:{0u,static_cast<UINT>(ODS_SELECTED),static_cast<UINT>(ODS_DISABLED)}){
            di.itemState=state;
            // Seed every state independently: a no-op or partial paint cannot inherit prior pixels.
            fill(mem,r,RGB(255,0,255));
            const bool painted=SendMessageW(dlg,WM_DRAWITEM,di.CtlID,reinterpret_cast<LPARAM>(&di))!=0;
            GdiFlush();
            const auto bg=state==ODS_SELECTED?RGB(216,216,216):RGB(235,235,235);
            const auto border=state==ODS_DISABLED?RGB(192,192,192):RGB(162,162,162);
            const auto ink=state==ODS_DISABLED?RGB(155,155,155):RGB(77,77,77);
            int strokes=0;
            for(int y=1;y<r.bottom-1;++y)for(int x=1;x<r.right-1;++x)
                if(GetPixel(mem,x,y)==ink)++strokes;
            const auto actualBorder=GetPixel(mem,0,0),actualBg=GetPixel(mem,1,1);
            const bool pass=painted&&actualBorder==border&&actualBg==bg&&strokes>=8;
            if(!pass)probe.diagnostics+=" copyPixel[id="+std::to_string(di.CtlID)+",state="+std::to_string(state)+
                ",paint="+std::to_string(painted)+",border="+std::to_string(actualBorder)+"/"+std::to_string(border)+
                ",bg="+std::to_string(actualBg)+"/"+std::to_string(bg)+",strokes="+std::to_string(strokes)+"]";
            states=states&&pass;
        }
        ok=states;SelectObject(mem,old);
    }else probe.diagnostics+=" copyDIB=0";
    if(bmp)DeleteObject(bmp);if(mem)DeleteDC(mem);
    return ok;
}
inline bool geometry_ok(HWND dlg,Context& c,DialogProbe& probe){
    auto list=GetDlgItem(dlg,Rows);RECT lr{},bounds{};
    GetClientRect(list,&lr);GetClientRect(dlg,&bounds);
    const auto& rows=c.job->result.rows;
    const bool titleOk=icon_installed(dlg,c);
    bool buttonsOk=true,uniformOk=true;
    bool ok=titleOk&&c.row==c.line+std::max(1,MulDiv(2,c.dpi,96));
    for(std::size_t i=0;i<rows.size();++i){
        const auto actual=SendMessageW(list,LB_GETITEMHEIGHT,i,0);
        ok=ok&&actual==row_height(c,rows[i],lr.right);
        if(!c.checksums)ok=ok&&actual==c.row;
        else ok=ok&&actual==c.checksumRow;
        if(c.checksums){
            RECT rr{},br{};auto button=GetDlgItem(dlg,CopyFirst+int(i));
            ok=ok&&button&&GetWindowRect(button,&br)&&SendMessageW(list,LB_GETITEMRECT,i,reinterpret_cast<LPARAM>(&rr))!=LB_ERR;
            MapWindowPoints(list,dlg,reinterpret_cast<POINT*>(&rr),2);
            MapWindowPoints(nullptr,dlg,reinterpret_cast<POINT*>(&br),2);
            ok=ok&&br.top>=rr.top&&br.bottom<=rr.bottom&&br.right<=bounds.right&&br.bottom<=bounds.bottom&&IsWindowEnabled(button);
            buttonsOk=copy_visual_ok(dlg,button,probe)&&buttonsOk;
        }
    }
    if(c.checksums){
        int tallest=0;
        uniformOk=rows.size()==5&&c.checksumLines.size()==rows.size();
        auto dc=GetDC(dlg);
        auto font=reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0));
        auto old=dc&&font?SelectObject(dc,font):nullptr;
        const int available=std::max(1,int(lr.right)-c.column-c.copyWidth-px(c,12));
        for(std::size_t i=0;i<c.checksumLines.size()&&i<rows.size();++i){
            std::wstring combined;
            for(const auto& line:c.checksumLines[i]){
                combined+=line;SIZE extent{};
                uniformOk=uniformOk&&dc&&GetTextExtentPoint32W(dc,line.c_str(),static_cast<int>(line.size()),&extent)&&extent.cx<=available;
            }
            uniformOk=uniformOk&&combined==rows[i].value;
            tallest=std::max(tallest,static_cast<int>(c.checksumLines[i].size())*c.row);
            RECT rr{};const bool got=SendMessageW(list,LB_GETITEMRECT,i,reinterpret_cast<LPARAM>(&rr))!=LB_ERR;
            uniformOk=uniformOk&&got&&rr.top>=0&&rr.bottom<=lr.bottom&&rr.bottom-rr.top==c.checksumRow;
        }
        if(old)SelectObject(dc,old);
        if(dc)ReleaseDC(dlg,dc);
        uniformOk=uniformOk&&tallest==c.checksumRow&&static_cast<int>(rows.size())*c.checksumRow<=lr.bottom;
        probe.diagnostics+=" uniformRows="+std::to_string(uniformOk)+", checksumRow="+std::to_string(c.checksumRow)+", listHeight="+std::to_string(lr.bottom);
    }
    ok=ok&&uniformOk;
    ok=ok&&!(GetWindowLongPtrW(dlg,GWL_STYLE)&WS_THICKFRAME)&&!IsWindowVisible(GetDlgItem(dlg,Value));
    const int expectedColumn=lr.right*(c.checksums?21:43)/100;
    if(c.column!=expectedColumn)probe.diagnostics+=" column="+std::to_string(c.column)+"/"+std::to_string(expectedColumn);
    ok=ok&&c.column==expectedColumn;
    ok=ok&&buttonsOk;
    probe.diagnostics+=" titleIcon="+std::to_string(titleOk)+", copyVisual="+std::to_string(buttonsOk);
    probe.diagnostics+=" fontHeight="+std::to_string(c.line)+", rowHeight="+std::to_string(c.row)+", dpi="+std::to_string(c.dpi)+", geometry="+std::to_string(ok);
    return ok;
}
#endif
inline INT_PTR CALLBACK proc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        auto& c=*reinterpret_cast<Context*>(lp);
        SetWindowLongPtrW(dlg,DWLP_USER,reinterpret_cast<LONG_PTR>(&c));
        EnableWindow(GetDlgItem(dlg,CopyAll),FALSE);
        ShowWindow(GetDlgItem(dlg,Value),SW_HIDE);
        if(c.checksums){
            ShowWindow(GetDlgItem(dlg,Value),SW_HIDE);ShowWindow(GetDlgItem(dlg,CopyValue),SW_HIDE);
            EnableWindow(GetDlgItem(dlg,CopyValue),FALSE);
            for(int i=0;i<5;++i){EnableWindow(GetDlgItem(dlg,CopyFirst+i),FALSE);ShowWindow(GetDlgItem(dlg,CopyFirst+i),SW_HIDE);}
        }else{ShowWindow(GetDlgItem(dlg,Heading),SW_HIDE);EnableWindow(GetDlgItem(dlg,CopyValue),FALSE);}
        metrics(dlg,c);
        ui::keepInWorkArea(dlg);
        set_inspection_icons(dlg,c);
        layout(dlg,c);
        SetFocus(GetDlgItem(dlg,IDCANCEL));
        c.started=std::chrono::steady_clock::now();
        try{
            if(!c.checksums&&!SetWindowSubclass(GetDlgItem(dlg,Rows),properties_list,1,reinterpret_cast<DWORD_PTR>(&c)))
                throw std::runtime_error("properties control");
            if(auto previous=previousJob.lock();previous&&!previous->done.load(std::memory_order_acquire))
                throw std::runtime_error("previous inspection cancelling");
            c.job=std::make_shared<Job>();
            previousJob=c.job;
#ifdef CPV_VISUAL_PROBE
            if(c.probe&&activeProbe)c.job->holdForCancel=activeProbe->cancel;
#endif
            if(!SetTimer(dlg,Poll,50,nullptr))throw std::runtime_error("timer");
            std::thread worker([job=c.job,target=c.target,checksums=c.checksums]{run(job,target,checksums);});
            worker.detach();
        }catch(...){
            KillTimer(dlg,Poll);c.job.reset();
            SetDlgItemTextW(dlg,Status,L"Unable to start inspection, or previous inspection is still cancelling.");
            if(c.probe)PostMessageW(dlg,WM_COMMAND,IDCANCEL,0);
        }
        return FALSE;
    }
    auto c=reinterpret_cast<Context*>(GetWindowLongPtrW(dlg,DWLP_USER));
    if(!c)return FALSE;
    if(msg==ui::dpi_changed){PostMessageW(dlg,ui::refresh,0,0);return FALSE;}
    if(msg==ui::refresh){
        if(c->bold){DeleteObject(c->bold);c->bold=nullptr;}
        metrics(dlg,*c);ui::keepInWorkArea(dlg);set_inspection_icons(dlg,*c);
        layout(dlg,*c);RedrawWindow(dlg,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);return TRUE;
    }
    if(msg==WM_MOUSEWHEEL&&!c->checksums){
        scroll_properties(GetDlgItem(dlg,Rows),*c,GET_WHEEL_DELTA_WPARAM(wp));
        return TRUE;
    }
    if(msg==WM_SIZE){layout(dlg,*c);return TRUE;}
    if(msg==WM_MEASUREITEM){auto d=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);if(d->CtlID==Rows){d->itemHeight=c->row;return TRUE;}}
    if(msg==WM_DRAWITEM){
        auto d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if(d->CtlID==Rows||d->CtlID==Heading||d->CtlID==Columns)draw_row(dlg,*c,*d);
        else if(d->CtlID==Status)draw_status(dlg,*c,*d);
        else if(d->CtlID>=CopyFirst&&d->CtlID<CopyFirst+5)draw_copy_icon(*c,*d);
        else return FALSE;
        // Dialog procedures return TRUE for handled messages, with the message result
        // separately stored in DWLP_MSGRESULT (WM_DRAWITEM requires TRUE).
        SetWindowLongPtrW(dlg,DWLP_MSGRESULT,TRUE);
        return TRUE;
    }
    if(msg==WM_DESTROY){if(c->bold){DeleteObject(c->bold);c->bold=nullptr;}return FALSE;}
    if(msg==WM_TIMER&&wp==Poll&&c->job){
#ifdef CPV_VISUAL_PROBE
        if(c->probe&&activeProbe){
            ++activeProbe->polls;
            if(activeProbe->cancel&&c->job->checkpoint.load(std::memory_order_acquire)){
                c->valid=!c->job->done.load(std::memory_order_acquire)&&!c->published&&
                    !IsWindowEnabled(GetDlgItem(dlg,CopyAll))&&!IsWindowEnabled(GetDlgItem(dlg,CopyValue));
                SendMessageW(dlg,WM_CLOSE,0,0);return TRUE;
            }
        }
#endif
        if(c->job->done.load(std::memory_order_acquire)){
            KillTimer(dlg,Poll);
            const bool ok=publish(dlg,*c);
            if(c->probe){
                auto& r=c->job->result;
                auto list=GetDlgItem(dlg,Rows);
                c->valid=ok&&GetFocus()==GetDlgItem(dlg,IDCANCEL)&&
                    SendMessageW(list,LB_GETCURSEL,0,0)==LB_ERR&&
                    SendMessageW(list,LB_GETCOUNT,0,0)==static_cast<LRESULT>(r.rows.size())&&
                    IsWindowEnabled(GetDlgItem(dlg,CopyAll))&&!IsWindowEnabled(GetDlgItem(dlg,CopyValue))&&
                    r.all.find(c->checksums?L"SHA512: ":L"File information\r\n")!=std::wstring::npos&&
                    r.all.find(c->target.path.filename().wstring())!=std::wstring::npos;
                if(c->valid)for(std::size_t i=0;i<r.rows.size();++i){
                    const auto n=SendMessageW(list,LB_GETTEXTLEN,i,0);
                    if(n<0){c->valid=false;break;}
                    std::wstring value(static_cast<std::size_t>(n)+1,L'\0');
                    SendMessageW(list,LB_GETTEXT,i,reinterpret_cast<LPARAM>(value.data()));
                    value.resize(static_cast<std::size_t>(n));
                    if(value!=r.rows[i].text){c->valid=false;break;}
                }
#ifdef CPV_VISUAL_PROBE
                if(c->valid&&!c->checksums){
                    c->valid=wheel_probe(dlg,list,c->row);
                    if(activeProbe)activeProbe->diagnostics+=" wheelStable="+std::to_string(c->valid);
                }
                if(activeProbe){
                    auto& probe=*activeProbe;
                    probe.all=r.all;probe.rowCount=static_cast<unsigned>(r.rows.size());probe.dpi=c->dpi;
                    probe.diagnostics+=" publish="+std::to_string(ok)+", base="+std::to_string(c->valid)+", count="+std::to_string(probe.rowCount);
                    if(probe.expectError)c->valid=!ok&&!c->published&&r.rows.empty()&&r.all.empty()&&!r.error.empty()&&!IsWindowEnabled(GetDlgItem(dlg,CopyAll));
                    else if(probe.cancel)c->valid=false;
                    else if(c->valid){
                        std::wstring reconstructed=c->checksums?L"File name: "+c->target.path.filename().wstring()+L"\r\n":L"";
                        for(const auto& row:r.rows){if(row.group&&!reconstructed.empty())reconstructed+=L"\r\n";reconstructed+=row.text+L"\r\n";}
                        c->valid=reconstructed==r.all&&geometry_ok(dlg,*c,probe);
                        if(probe.copy){
                            if(c->checksums){
                                bool copied=r.rows.size()==5;
                                for(int i=0;i<5&&i<int(r.rows.size());++i){
                                    SendMessageW(GetDlgItem(dlg,CopyFirst+i),BM_CLICK,0,0);
                                    copied=clipboard_equals(dlg,r.rows[i].value)&&copied;
                                }
                                probe.diagnostics+=" perRowCopy="+std::to_string(copied);
                                c->valid=c->valid&&copied;
                            }else{
                                auto it=std::find_if(r.rows.rbegin(),r.rows.rend(),[](const Row& row){return !row.value.empty();});
                                if(it==r.rows.rend())c->valid=false;
                                else{
                                    const auto index=static_cast<WPARAM>(r.rows.size()-1-(it-r.rows.rbegin()));
                                    SendMessageW(list,LB_SETCURSEL,index,0);
                                    SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(Rows,LBN_SELCHANGE),reinterpret_cast<LPARAM>(list));
                                    SendMessageW(dlg,WM_COMMAND,CopyValue,0);
                                    const bool copied=IsWindowEnabled(GetDlgItem(dlg,CopyValue))&&clipboard_equals(dlg,it->value);
                                    c->valid=c->valid&&copied;
                                    probe.diagnostics+=" selectedCopy="+std::to_string(copied);
                                }
                            }
                            SendMessageW(dlg,WM_COMMAND,CopyAll,0);
                            const bool all=clipboard_equals(dlg,r.all);
                            probe.diagnostics+=" clipboardAll="+std::to_string(all);c->valid=c->valid&&all;
                            const int oldColumn=c->column;
                            SendMessageW(GetDlgItem(dlg,Columns),WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(oldColumn,2));
                            SendMessageW(GetDlgItem(dlg,Columns),WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(oldColumn-px(*c,12),2));
                            SendMessageW(GetDlgItem(dlg,Columns),WM_LBUTTONUP,0,MAKELPARAM(oldColumn-px(*c,12),2));
                            c->valid=c->valid&&c->column==oldColumn&&geometry_ok(dlg,*c,probe);
                        }
                    }
                }
#endif
                PostMessageW(dlg,WM_COMMAND,IDCANCEL,0);
            }
        }else if(c->checksums){
            auto text=L"Calculating... "+std::to_wstring(c->job->progress.load(std::memory_order_relaxed))+L" / "+std::to_wstring(c->target.snapshot.size)+L" bytes";
            SetDlgItemTextW(dlg,Status,text.c_str());InvalidateRect(GetDlgItem(dlg,Status),nullptr,TRUE);
        }
        if(c->probe&&std::chrono::steady_clock::now()-c->started>std::chrono::seconds(20))
            PostMessageW(dlg,WM_COMMAND,IDCANCEL,0);
        return TRUE;
    }
    if(msg==WM_COMMAND){
        const auto id=LOWORD(wp);
        if(id==IDCANCEL||id==IDOK){if(c->job)c->job->stop.request_stop();KillTimer(dlg,Poll);EndDialog(dlg,IDCANCEL);return TRUE;}
        if(id==Rows&&HIWORD(wp)==LBN_SELCHANGE){selection(dlg,*c);return TRUE;}
        if(c->published&&c->checksums&&id>=CopyFirst&&id<CopyFirst+5){
            const auto i=static_cast<std::size_t>(id-CopyFirst);
            const auto& rows=c->job->result.rows;
            if(i<rows.size()){
                if(!clipboard(dlg,rows[i].value))SetDlgItemTextW(dlg,Status,L"Unable to copy the selected text.");
            }
            return TRUE;
        }
        if(c->published&&(id==CopyAll||id==CopyValue)){
            const auto& r=c->job->result;
            std::wstring text;
            if(id==CopyAll)text=r.all;
            else{auto i=SendDlgItemMessageW(dlg,Rows,LB_GETCURSEL,0,0);if(i>=0&&static_cast<std::size_t>(i)<r.rows.size())text=r.rows[static_cast<std::size_t>(i)].value;}
            if(!clipboard(dlg,text)){SetDlgItemTextW(dlg,Status,L"Unable to copy the selected text.");ShowWindow(GetDlgItem(dlg,Status),SW_SHOW);InvalidateRect(GetDlgItem(dlg,Status),nullptr,TRUE);}
            return TRUE;
        }
    }
    if(msg==WM_CLOSE){if(c->job)c->job->stop.request_stop();KillTimer(dlg,Poll);EndDialog(dlg,IDCANCEL);return TRUE;}
    return FALSE;
}
}
inline bool show_inspection(HWND owner,InspectionTarget target,bool checksums,bool probe=false){
    using namespace inspection_detail;
    try{
        std::vector<WORD> b;
        auto word=[&](WORD n){b.push_back(n);};
        auto dword=[&](DWORD n){word(static_cast<WORD>(n));word(static_cast<WORD>(n>>16));};
        auto str=[&](const wchar_t* s){while(*s)word(static_cast<WORD>(*s++));word(0);};
        dword(WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|DS_SETFONT|DS_CENTER);dword(0);
        word(checksums?13:8);word(0);word(0);word(checksums?440:365);word(checksums?184:290);word(0);word(0);
        str(checksums?L"Checksums":L"Properties");word(9);str(L"Segoe UI");
        auto item=[&](DWORD style,WORD x,WORD y,WORD w,WORD h,WORD id,WORD cls,const wchar_t* text){
            if(b.size()%2)word(0);
            dword(style|WS_CHILD|WS_VISIBLE);dword(0);word(x);word(y);word(w);word(h);word(id);
            word(0xffff);word(cls);str(text);word(0);
        };
        item(SS_OWNERDRAW,8,8,299,22,Status,0x82,checksums?L"Calculating...":L"Reading image properties...");
        item(WS_BORDER|WS_CLIPSIBLINGS|WS_TABSTOP|LBS_NOTIFY|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|(checksums?LBS_OWNERDRAWVARIABLE:LBS_OWNERDRAWFIXED|WS_VSCROLL),8,32,299,133,Rows,0x83,L"");
        item(WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL|ES_READONLY,8,171,299,14,Value,0x81,L"");
        item(BS_PUSHBUTTON|WS_TABSTOP,8,194,62,16,CopyValue,0x80,L"Copy Value");
        item(BS_PUSHBUTTON|WS_TABSTOP,76,194,62,16,CopyAll,0x80,L"Copy All");
        item(BS_DEFPUSHBUTTON|WS_TABSTOP,245,194,62,16,IDCANCEL,0x80,L"Close");
        item(SS_OWNERDRAW,8,8,299,12,Columns,0x82,L"");
        item(SS_OWNERDRAW,8,8,299,12,Heading,0x82,L"");
        if(checksums)for(int i=0;i<5;++i)item(BS_OWNERDRAW|WS_TABSTOP|WS_CLIPSIBLINGS,8,8,30,12,static_cast<WORD>(CopyFirst+i),0x80,L"Copy");
        Context c{std::move(target),checksums,probe};
        const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),reinterpret_cast<const DLGTEMPLATE*>(b.data()),owner,proc,reinterpret_cast<LPARAM>(&c));
        if(c.titleSmall)DestroyIcon(c.titleSmall);
        if(c.titleLarge)DestroyIcon(c.titleLarge);
        if(c.job)c.job->stop.request_stop();
#ifdef CPV_VISUAL_PROBE
        if(probe&&activeProbe){
            activeProbe->elapsedMs=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now()-c.started).count());
            if(activeProbe->cancel){
                const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
                while(c.job&&!c.job->done.load(std::memory_order_acquire)&&std::chrono::steady_clock::now()<deadline)
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                c.valid=c.valid&&c.job&&c.job->done.load(std::memory_order_acquire)&&
                    c.job->result.all.empty()&&c.job->result.rows.empty()&&c.job->result.error==L"Cancelled."&&activeProbe->elapsedMs<2000;
            }
        }
#endif
        return result!=-1&&(!probe||c.valid);
    }catch(...){return false;}
}
}
