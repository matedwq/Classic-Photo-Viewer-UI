#pragma once
#include <windows.h>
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
inline constexpr int Status=301,Rows=302,Value=303,CopyValue=304,CopyAll=305;
inline constexpr UINT_PTR Poll=1;
struct Row {std::wstring text,value;};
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
    out.rows.push_back({text,std::move(value)});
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
                append(out,L"File name",target.path.filename().wstring());
                append(out,L"File size",wide(format_iec_size(v.bytes)));
                append(out,L"Exact bytes",std::to_wstring(v.bytes));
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
            auto properties=inspect_image_properties(bytes,file,target.width,target.height);
            if(snapshot_file(target.path)!=target.snapshot||token.stop_requested())throw std::runtime_error("source changed or cancelled");
            out.all=wide(properties.copy_all());
            for(const auto& section:properties.sections()){
                out.rows.push_back({wide(section.label),{}});
                for(const auto& row:section.rows)out.rows.push_back({wide(row.label+": "+row.value),wide(row.value)});
                out.rows.push_back({L"",{}});
            }
            if(!out.rows.empty())out.rows.pop_back();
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
inline bool geometry_ok(HWND dlg,DialogProbe& probe){
    RECT bounds{};if(!GetClientRect(dlg,&bounds))return false;
    RECT prev{};bool first=true;
    for(int id:{Status,Rows,Value,CopyValue,CopyAll,IDCANCEL}){
        RECT r{};auto child=GetDlgItem(dlg,id);
        if(!child||!GetWindowRect(child,&r))return false;
        MapWindowPoints(nullptr,dlg,reinterpret_cast<POINT*>(&r),2);
        if(r.left<0||r.top<0||r.right>bounds.right||r.bottom>bounds.bottom||r.right<=r.left||r.bottom<=r.top)return false;
        if(!first&&r.top<prev.top)return false;
        prev=r;first=false;
    }
    // Win32 list boxes hide a scrollbar when the content fits. Do not
    // require WS_VSCROLL/WS_HSCROLL unconditionally for a short list.
    auto list=GetDlgItem(dlg,Rows);
    RECT client{};if(!GetClientRect(list,&client))return false;
    const auto count=SendMessageW(list,LB_GETCOUNT,0,0);
    const auto itemHeight=SendMessageW(list,LB_GETITEMHEIGHT,0,0);
    const auto extent=SendMessageW(list,LB_GETHORIZONTALEXTENT,0,0);
    const auto style=GetWindowLongPtrW(list,GWL_STYLE);
    if(count<=0||itemHeight<=0||extent<=0)return false;
    const bool needV=count*itemHeight>client.bottom-client.top;
    const bool needH=extent>client.right-client.left;
    const bool vOK=!needV||(style&WS_VSCROLL)!=0;
    const bool hOK=!needH||(style&WS_HSCROLL)!=0;
    probe.diagnostics+=" geometry rows="+std::to_string(count)+", itemHeight="+std::to_string(itemHeight)+
        ", client="+std::to_string(client.right-client.left)+"x"+std::to_string(client.bottom-client.top)+
        ", extent="+std::to_string(extent)+", V needed/present="+std::to_string(needV)+"/"+std::to_string((style&WS_VSCROLL)!=0)+
        ", H needed/present="+std::to_string(needH)+"/"+std::to_string((style&WS_HSCROLL)!=0);
    return (GetWindowLongPtrW(GetDlgItem(dlg,Value),GWL_STYLE)&ES_READONLY)!=0&&vOK&&hOK;
}
#endif
struct Context {
    InspectionTarget target;
    bool checksums{},probe{},valid{},published{};
    std::shared_ptr<Job> job;
    std::chrono::steady_clock::time_point started;
};
inline void selection(HWND dlg,Context& c){
    auto i=SendDlgItemMessageW(dlg,Rows,LB_GETCURSEL,0,0);
    const std::wstring* value=nullptr;
    if(c.published&&i>=0&&static_cast<std::size_t>(i)<c.job->result.rows.size())
        value=&c.job->result.rows[static_cast<std::size_t>(i)].value;
    SetDlgItemTextW(dlg,Value,value?value->c_str():L"");
    SendDlgItemMessageW(dlg,Value,EM_SETSEL,0,0);
    EnableWindow(GetDlgItem(dlg,CopyValue),value&&!value->empty());
}
inline bool publish(HWND dlg,Context& c){
    const auto& r=c.job->result;
    if(!r.error.empty()){SetDlgItemTextW(dlg,Status,r.error.c_str());return false;}
    auto list=GetDlgItem(dlg,Rows);
    int extent=0;auto dc=GetDC(list);
    auto font=reinterpret_cast<HFONT>(SendMessageW(list,WM_GETFONT,0,0));
    HGDIOBJ old=dc&&font?SelectObject(dc,font):nullptr;
    bool ok=true;
    for(const auto& row:r.rows){
        if(SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(row.text.c_str()))<0){ok=false;break;}
        SIZE size{};if(dc&&GetTextExtentPoint32W(dc,row.text.c_str(),static_cast<int>(row.text.size()),&size))extent=std::max(extent,static_cast<int>(size.cx));
    }
    if(dc){if(old)SelectObject(dc,old);ReleaseDC(list,dc);}
    if(!ok){SendMessageW(list,LB_RESETCONTENT,0,0);SetDlgItemTextW(dlg,Status,L"Unable to display inspection results.");return false;}
    SendMessageW(list,LB_SETHORIZONTALEXTENT,extent+16,0);
    SendMessageW(list,LB_SETCURSEL,static_cast<WPARAM>(-1),0);
    SetDlgItemTextW(dlg,Status,L"Complete. Select a value to copy, or use Copy All.");
    c.published=true;EnableWindow(GetDlgItem(dlg,CopyAll),TRUE);
    selection(dlg,c);
    return true;
}
inline INT_PTR CALLBACK proc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        auto& c=*reinterpret_cast<Context*>(lp);
        SetWindowLongPtrW(dlg,DWLP_USER,reinterpret_cast<LONG_PTR>(&c));
        EnableWindow(GetDlgItem(dlg,CopyAll),FALSE);EnableWindow(GetDlgItem(dlg,CopyValue),FALSE);
        SetFocus(GetDlgItem(dlg,IDCANCEL));
        c.started=std::chrono::steady_clock::now();
        try{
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
                // Actual displayed list contents must match the worker data.
                if(c->valid)for(std::size_t i=0;i<r.rows.size();++i){
                    const auto n=SendMessageW(list,LB_GETTEXTLEN,i,0);
                    if(n<0){c->valid=false;break;}
                    std::wstring value(static_cast<std::size_t>(n)+1,L'\0');
                    SendMessageW(list,LB_GETTEXT,i,reinterpret_cast<LPARAM>(value.data()));
                    value.resize(static_cast<std::size_t>(n));
                    if(value!=r.rows[i].text){c->valid=false;break;}
                }
#ifdef CPV_VISUAL_PROBE
                if(activeProbe){
                    auto& probe=*activeProbe;
                    probe.all=r.all;probe.rowCount=static_cast<unsigned>(r.rows.size());
                    probe.diagnostics+=" publish="+std::to_string(ok)+", base="+std::to_string(c->valid)+
                        ", focusClose="+std::to_string(GetFocus()==GetDlgItem(dlg,IDCANCEL))+
                        ", count="+std::to_string(probe.rowCount)+", error="+std::to_string(!r.error.empty());
                    if(auto dc=GetDC(dlg)){probe.dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(dlg,dc);}
                    if(probe.expectError)c->valid=!ok&&!c->published&&r.rows.empty()&&r.all.empty()&&!r.error.empty()&&
                        !IsWindowEnabled(GetDlgItem(dlg,CopyAll))&&!IsWindowEnabled(GetDlgItem(dlg,CopyValue));
                    else if(probe.cancel)c->valid=false;
                    else if(c->valid){
                        std::wstring reconstructed;
                        for(const auto& row:r.rows)reconstructed+=row.text+L"\r\n";
                        const bool textOK=reconstructed==r.all;
                        const bool geometry=geometry_ok(dlg,probe);
                        probe.diagnostics+=" exactText="+std::to_string(textOK)+", geometryOK="+std::to_string(geometry)+", dpi="+std::to_string(probe.dpi);
                        c->valid=textOK&&geometry&&probe.dpi>0;
                        // Collect clipboard diagnostics even when geometry fails.
                        if(probe.copy){
                            auto i=std::find_if(r.rows.rbegin(),r.rows.rend(),[](const Row& row){return !row.value.empty();});
                            if(i==r.rows.rend())c->valid=false;
                            else{
                                const auto index=static_cast<WPARAM>(r.rows.size()-1-(i-r.rows.rbegin()));
                                SendMessageW(list,LB_SETCURSEL,index,0);
                                SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(Rows,LBN_SELCHANGE),reinterpret_cast<LPARAM>(list));
                                auto edit=GetDlgItem(dlg,Value);
                                std::wstring selected(i->value.size()+1,L'\0');
                                const int n=GetWindowTextW(edit,selected.data(),static_cast<int>(selected.size()));
                                selected.resize(n);
                                DWORD a=1,b=1;
                                SendMessageW(edit,EM_GETSEL,reinterpret_cast<WPARAM>(&a),reinterpret_cast<LPARAM>(&b));
                                SendMessageW(dlg,WM_COMMAND,CopyValue,0);
                                const bool selectedOK=selected==i->value;
                                const bool unselected=a==0&&b==0;
                                const bool enabled=IsWindowEnabled(GetDlgItem(dlg,CopyValue))!=FALSE;
                                const bool copiedValue=clipboard_equals(dlg,i->value);
                                SendMessageW(dlg,WM_COMMAND,CopyAll,0);
                                const bool copiedAll=clipboard_equals(dlg,r.all);
                                probe.diagnostics+=" selected="+std::to_string(selectedOK)+", selectionClear="+std::to_string(unselected)+
                                    ", copyEnabled="+std::to_string(enabled)+", clipboardValue="+std::to_string(copiedValue)+
                                    ", clipboardAll="+std::to_string(copiedAll)+", selectedChars="+std::to_string(selected.size())+
                                    ", expectedChars="+std::to_string(i->value.size());
                                c->valid=c->valid&&selectedOK&&unselected&&enabled&&copiedValue&&copiedAll;
                                RECT client{};GetClientRect(list,&client);
                                const auto itemHeight=SendMessageW(list,LB_GETITEMHEIGHT,0,0);
                                if(itemHeight>0&&r.rows.size()*static_cast<std::size_t>(itemHeight)>static_cast<std::size_t>(client.bottom-client.top)){
                                    SendMessageW(list,LB_SETTOPINDEX,index,0);
                                    const bool scroll=SendMessageW(list,LB_GETTOPINDEX,0,0)>0;
                                    probe.diagnostics+=" verticalScroll="+std::to_string(scroll);
                                    c->valid=c->valid&&scroll;
                                }
                            }
                        }
                    }
                }
#endif
                PostMessageW(dlg,WM_COMMAND,IDCANCEL,0);
            }
        }else if(c->checksums){
            auto text=L"Calculating... "+std::to_wstring(c->job->progress.load(std::memory_order_relaxed))+L" / "+std::to_wstring(c->target.snapshot.size)+L" bytes";
            SetDlgItemTextW(dlg,Status,text.c_str());
        }
        if(c->probe&&std::chrono::steady_clock::now()-c->started>std::chrono::seconds(20))
            PostMessageW(dlg,WM_COMMAND,IDCANCEL,0);
        return TRUE;
    }
    if(msg==WM_COMMAND){
        const auto id=LOWORD(wp);
        if(id==IDCANCEL||id==IDOK){if(c->job)c->job->stop.request_stop();KillTimer(dlg,Poll);EndDialog(dlg,IDCANCEL);return TRUE;}
        if(id==Rows&&HIWORD(wp)==LBN_SELCHANGE){selection(dlg,*c);return TRUE;}
        if(c->published&&(id==CopyAll||id==CopyValue)){
            const auto& r=c->job->result;
            std::wstring text;
            if(id==CopyAll)text=r.all;
            else{auto i=SendDlgItemMessageW(dlg,Rows,LB_GETCURSEL,0,0);if(i>=0&&static_cast<std::size_t>(i)<r.rows.size())text=r.rows[static_cast<std::size_t>(i)].value;}
            if(!clipboard(dlg,text))SetDlgItemTextW(dlg,Status,L"Unable to copy the selected text.");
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
        dword(WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_SETFONT|DS_CENTER);dword(0);
        word(6);word(0);word(0);word(315);word(218);word(0);word(0);
        str(checksums?L"Checksums":L"Properties");word(9);str(L"Segoe UI");
        auto item=[&](DWORD style,WORD x,WORD y,WORD w,WORD h,WORD id,WORD cls,const wchar_t* text){
            if(b.size()%2)word(0);
            dword(style|WS_CHILD|WS_VISIBLE);dword(0);word(x);word(y);word(w);word(h);word(id);
            word(0xffff);word(cls);str(text);word(0);
        };
        item(SS_LEFT,8,8,299,22,Status,0x82,checksums?L"Calculating...":L"Reading image properties...");
        item(WS_BORDER|WS_VSCROLL|WS_HSCROLL|WS_TABSTOP|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT,8,32,299,133,Rows,0x83,L"");
        item(WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL|ES_READONLY,8,171,299,14,Value,0x81,L"");
        item(BS_PUSHBUTTON|WS_TABSTOP,8,194,62,16,CopyValue,0x80,L"Copy Value");
        item(BS_PUSHBUTTON|WS_TABSTOP,76,194,62,16,CopyAll,0x80,L"Copy All");
        item(BS_DEFPUSHBUTTON|WS_TABSTOP,245,194,62,16,IDCANCEL,0x80,L"Close");
        Context c{std::move(target),checksums,probe};
        const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),reinterpret_cast<const DLGTEMPLATE*>(b.data()),owner,proc,reinterpret_cast<LPARAM>(&c));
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
