#include "benchmark.hpp"
#include "benchmark_data.hpp"
#include "benchmark_reference.hpp"
#include "benchmark_ids.h"
#include "dialog_style.hpp"
#include "update_network.hpp"
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <sstream>
#include <iomanip>
#include <thread>

namespace cpv::bench {
namespace {
namespace fs=std::filesystem;
using Data=std::shared_ptr<const Bytes>;
using Path=fs::path;
std::wstring wide(std::string_view s){return {s.begin(),s.end()};}
std::wstring decimal(double n,int precision=2){
    std::wostringstream s;s<<std::fixed<<std::setprecision(precision)<<n;return s.str();
}
Path location(){
    wchar_t path[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,path)))return {};
    return Path(path)/L"ClassicPhotoViewer"/L"CPV-1.cpvbench";
}
Bytes read_file(const Path& path,std::size_t limit){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f||f.tellg()<=0||std::uint64_t(f.tellg())>limit)throw std::runtime_error("File missing, empty or too large.");
    Bytes b(static_cast<std::size_t>(f.tellg()));
    f.seekg(0);
    if(!f.read(reinterpret_cast<char*>(b.data()),std::streamsize(b.size())))throw std::runtime_error("Cannot read file.");
    return b;
}
void write_file(const Path& path,View bytes){
    // Publish only a fully written sibling. Never truncate an existing file
    // if writing fails or the destination is locked.
    wchar_t tmp[MAX_PATH]{};
    if(!GetTempFileNameW(path.parent_path().c_str(),L"CPV",0,tmp))throw std::runtime_error("Cannot create a temporary file.");
    try{
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
        out.close();
        if(!out||!MoveFileExW(tmp,path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Unable to save file.");
    }catch(...){DeleteFileW(tmp);throw;}
}
Bytes fetch(std::stop_token stop,const Notify& notify){
    auto transport=update::native_transport();
    auto response=transport->get({"raw.githubusercontent.com",pack_path},update::RequestKind::asset,stop);
    auto& head=response->head();
    if(head.status!=200||!head.identity_encoding||head.content_length.value_or(pack_size())!=pack_size())
        throw std::runtime_error("Cannot download CPV-1. Use Load data to open a local copy.");
    Bytes bytes(pack_size());
    std::size_t used=0;
    while(used<bytes.size()){
        auto n=response->read(std::span(bytes).subspan(used),stop);
        if(!n)throw std::runtime_error("Incomplete CPV-1 download.");
        used+=n;
        notify({unsigned(used),unsigned(bytes.size()),0,"Downloading CPV-1",{}});
    }
    std::uint8_t extra{};
    if(response->read({&extra,1},stop))throw std::runtime_error("Unexpected data after CPV-1.");
    return bytes;
}
Path choose(HWND dlg,const wchar_t* filter,DWORD& index,bool save=false){
    wchar_t name[4096]{};
    OPENFILENAMEW ofn{sizeof(ofn)};
    ofn.hwndOwner=dlg;ofn.lpstrFile=name;ofn.nMaxFile=DWORD(std::size(name));
    ofn.lpstrFilter=filter;ofn.nFilterIndex=index;
    ofn.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT|
              (save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save)ofn.lpstrDefExt=L"json";
    if(!(save?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn)))return {};
    index=ofn.nFilterIndex;
    return name;
}
struct Job {
    std::mutex guard;
    Progress progress{};
    bool changed=false;
    std::optional<Report> result;
    Data data;
    std::wstring error;
    bool stopped=false,cached=false;
    std::atomic<bool> finished{};
    std::jthread thread; // joins before destruction of shared fields
};
struct Dialog {
    HWND dlg{},list{};
    ui::Icons icons;
    Data data;
    Path cached;
    std::unique_ptr<Job> job;
    bool closing=false;
    std::optional<Report> report,previous;
    std::vector<Simd> choices;
    unsigned shown=0;
    bool custom_colors=false;
    std::array<double,2*cases.size()> bars{},changes{};
    void palette(){
        HIGHCONTRASTW hc{sizeof(hc)};
        custom_colors=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&
            !(hc.dwFlags&HCF_HIGHCONTRASTON)&&GetSysColor(COLOR_WINDOW)==RGB(255,255,255);
    }
    LRESULT draw(NMLVCUSTOMDRAW& d){
        if(!custom_colors)return CDRF_DODEFAULT;
        const auto& cd=d.nmcd;
        if(cd.dwDrawStage==CDDS_PREPAINT)return CDRF_NOTIFYITEMDRAW;
        if(cd.dwDrawStage==CDDS_ITEMPREPAINT)return CDRF_NOTIFYSUBITEMDRAW;
        auto i=cd.dwItemSpec;
        if(cd.dwDrawStage!=(CDDS_ITEMPREPAINT|CDDS_SUBITEM)||i>=shown||
           ListView_GetItemState(list,int(i),LVIS_SELECTED))return CDRF_DODEFAULT;
        if(d.iSubItem==7&&previous&&std::abs(changes[i])>=0.05)
            d.clrText=changes[i]>0?RGB(0,104,60):RGB(172,37,37);
        if(d.iSubItem!=1)return CDRF_DODEFAULT;
        RECT box{};
        if(!ListView_GetSubItemRect(list,int(i),1,LVIR_BOUNDS,&box))return CDRF_DODEFAULT;
        wchar_t value[64]{};
        ListView_GetItemText(list,int(i),1,value,64);
        const auto dc=cd.hdc;
        int saved=SaveDC(dc);
        if(!saved)return CDRF_DODEFAULT;
        FillRect(dc,&box,GetSysColorBrush(COLOR_WINDOW));
        auto bar=box;
        InflateRect(&bar,-2,-1);
        bar.right=bar.left+int((bar.right-bar.left)*bars[i]);
        SetDCBrushColor(dc,RGB(210,232,250));
        FillRect(dc,&bar,reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(list,WM_GETFONT,0,0)));
        SetTextColor(dc,GetSysColor(COLOR_WINDOWTEXT));
        SetBkMode(dc,TRANSPARENT);
        box.right-=6;
        DrawTextW(dc,value,-1,&box,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        RestoreDC(dc,saved);
        return CDRF_SKIPDEFAULT;
    }
    void text(int id,const std::wstring& s){SetDlgItemTextW(dlg,id,s.c_str());}
    void enable(int id,bool value){EnableWindow(GetDlgItem(dlg,id),value);}
    unsigned selection(int id)const{return unsigned(SendDlgItemMessageW(dlg,id,CB_GETCURSEL,0,0));}
    bool checked(int id)const{return IsDlgButtonChecked(dlg,id)==BST_CHECKED;}
    void status(const std::wstring& value){text(ID_BENCH_STATUS,value);}
    Config options(){
        Config c;
        c.mode=Mode(selection(ID_BENCH_MODE));
        c.execution=Threads(selection(ID_BENCH_THREADS));
        c.isa=choices.at(selection(ID_BENCH_SIMD));
        if(c.mode==Mode::custom){
            c.selected=0;c.tasks=0;
            for(unsigned i=0;i<formats.size();++i)if(checked(ID_BENCH_FIRST+i))c.selected|=1u<<i;
            if(checked(ID_BENCH_PHOTOS))c.tasks|=photo;
            if(checked(ID_BENCH_THUMBS))c.tasks|=thumb;
            if(checked(ID_BENCH_ANIM))c.tasks|=animation;
        }
        if(c.mode==Mode::stress){
            c.minutes=GetDlgItemInt(dlg,ID_BENCH_MINUTES,nullptr,FALSE);
            if(!c.minutes||c.minutes>1440)throw std::runtime_error("Enter 1 to 1440 minutes.");
        }
        return c;
    }
    void controls(){
        bool idle=!job;
        auto mode=Mode(selection(ID_BENCH_MODE));
        for(int id:{ID_BENCH_MODE,ID_BENCH_THREADS,ID_BENCH_SIMD,ID_BENCH_RUN,ID_BENCH_FETCH,ID_BENCH_LOAD})
            enable(id,idle);
        enable(ID_BENCH_STOP,!idle);
        enable(ID_BENCH_MINUTES,idle&&mode==Mode::stress);
        for(int i=0;i<10;++i)enable(ID_BENCH_FIRST+i,idle&&mode==Mode::custom);
        for(int id:{ID_BENCH_PHOTOS,ID_BENCH_THUMBS,ID_BENCH_ANIM})enable(id,idle&&mode==Mode::custom);
        enable(ID_BENCH_COMPARE,idle&&report&&report->complete&&report->config.mode!=Mode::stress);
        enable(ID_BENCH_SAVE,idle&&report.has_value());
    }
    void size_columns(){
        RECT bounds{};
        GetClientRect(list,&bounds);
        const int width=bounds.right-GetSystemMetrics(SM_CXVSCROLL)-6;
        constexpr int shares[]={216,147,137,88,80,81,144,107};
        for(int i=0;i<8;++i)ListView_SetColumnWidth(list,i,width*shares[i]/1000);
    }
    void init(){
        palette();
        icons.apply(dlg,ui::dpi_for(dlg));
        auto m=system_info();
        text(ID_BENCH_MACHINE,wide(m.cpu)+L"     "+std::to_wstring(m.cores)+L" cores / "+
            std::to_wstring(m.logical)+L" threads     "+decimal(m.ram_mib/1024.,1)+L" GiB");
        text(ID_BENCH_ISAS,L"SIMD    "+wide(m.features));
        auto combo=[&](int id,const auto& names){
            for(auto name:names)SendDlgItemMessageW(dlg,id,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wide(name).c_str()));
            SendDlgItemMessageW(dlg,id,CB_SETCURSEL,0,0);
        };
        combo(ID_BENCH_MODE,modes);combo(ID_BENCH_THREADS,threads);
        std::vector<const char*> names;
        for(unsigned i=0;i<simd.size();++i)if(supported(Simd(i))){choices.push_back(Simd(i));names.push_back(simd[i]);}
        combo(ID_BENCH_SIMD,names);
        SetDlgItemInt(dlg,ID_BENCH_MINUTES,10,FALSE);
        SendDlgItemMessageW(dlg,ID_BENCH_MINUTES,EM_SETLIMITTEXT,4,0);
        for(int id=ID_BENCH_PHOTOS;id<ID_BENCH_FIRST+10;++id)CheckDlgButton(dlg,id,BST_CHECKED);
        list=GetDlgItem(dlg,ID_BENCH_LIST);
        ListView_SetExtendedListViewStyle(list,LVS_EX_DOUBLEBUFFER|LVS_EX_FULLROWSELECT|LVS_EX_LABELTIP);
        int col=0;
        for(auto name:{L"Test",L"Performance",L"Rate",L"Time (ms)",L"P95",L"MiB",L"Previous",L"Change"}){
            LVCOLUMNW column{};
            column.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_FMT;column.cx=80;column.pszText=const_cast<wchar_t*>(name);
            column.fmt=col?LVCFMT_RIGHT:LVCFMT_LEFT;
            ListView_InsertColumn(list,col,&column);
            ++col;
        }
        size_columns();
        SendDlgItemMessageW(dlg,ID_BENCH_PROGRESS,PBM_SETRANGE32,0,1000);
        cached=location();
        std::error_code ec;
        bool installed=!cached.empty()&&fs::file_size(cached,ec)==pack_size()&&!ec;
        text(ID_BENCH_PACK,installed?L"CPV-1   /   Local copy":L"CPV-1   /   "+decimal(pack_size()/1048576.,1)+L" MiB");
        status(installed?L"Ready. Inputs are verified before timing.":L"Download data once or load CPV-1 from disk. A BMP-only Custom test works without the pack.");
        text(ID_BENCH_SCORE,L"Photo     —             Thumbnail     —             Animation     —             Overall     —");
        controls();
    }
    void rows(const std::vector<Result>& results,bool refresh=false){
        auto start=refresh?0u:shown;
        for(unsigned i=start;i<results.size();++i){
            const auto& r=results[i];
            if(i>=shown){
                auto name=wide(label(r));
                LVITEMW item{};
                item.mask=LVIF_TEXT;item.iItem=int(i);item.pszText=name.data();
                ListView_InsertItem(list,&item);
            }
            auto cell=[&](int col,std::wstring value){ListView_SetItemText(list,int(i),col,value.data());};
            auto c=cases[r.index];
            double units=r.task==photo?double(c.w)*c.h/1e6:r.task==animation?c.frames:1.;
            double base=1000*units/detail::reference[r.index][r.task==thumb].ms;
            bars[i]=r.rate/(base+r.rate); // 50% means equal to the frozen baseline.
            cell(1,wide(performance(r)));
            cell(2,r.task==photo?L"—":decimal(r.rate,1)+(r.task==animation?L" FPS":L" thumb/s"));
            cell(3,decimal(r.median_ms));cell(4,decimal(r.p95_ms));cell(5,decimal(r.working_set/1048576.,1));
            if(previous){
                auto& old=previous->rows.at(i);
                double delta=changes[i]=100*(r.rate/old.rate-1);
                cell(6,wide(performance(old)));
                cell(7,(delta>0?L"+":L"")+decimal(delta,1)+L"%");
            }
        }
        if(results.size()>shown)ListView_EnsureVisible(list,int(results.size())-1,FALSE);
        shown=unsigned(results.size());
    }
    void scores(){
        auto show=[](double n){return n>0?decimal(n,0):std::wstring(L"—");};
        auto& s=report->scores;
        text(ID_BENCH_SCORE,L"Photo    "+show(s.photos)+L"           Thumbnail    "+show(s.thumbnails)+
            L"           Animation    "+show(s.animations)+L"           Overall    "+show(s.overall)+
            L"           Peak    "+decimal(report->peak_bytes/1048576.,1)+L" MiB");
    }
    void start(int id){
        if(job)return;
        Config cfg;
        Path file;
        if(id==ID_BENCH_LOAD){
            DWORD index=1;
            file=choose(dlg,L"CPV-1 benchmark data\0*.cpvbench\0\0",index);
            if(file.empty())return;
        }
        if(id==ID_BENCH_RUN){
            cfg=options();
            if(!cfg.tasks||!cfg.selected)
                throw std::runtime_error("Select at least one applicable format and test.");
            if(!data&&(cfg.selected&~(1u<<6)))file=cached;
            report.reset();previous.reset();shown=0;ListView_DeleteAllItems(list);
            text(ID_BENCH_SCORE,L"Only complete, verified runs qualify for scores.");
        }
        status(id==ID_BENCH_FETCH?L"Downloading CPV-1...":L"Preparing and checking inputs...");
        SendDlgItemMessageW(dlg,ID_BENCH_PROGRESS,PBM_SETPOS,0,0);
        auto next=std::make_unique<Job>();
        auto* j=next.get();
        j->thread=std::jthread([j,id,cfg,file,cache=cached,loaded=data](std::stop_token stop){
            try{
                auto notify=[j](const Progress& p){
                    std::lock_guard lock(j->guard);j->progress=p;j->changed=true;
                };
                Data active=loaded;
                if(id==ID_BENCH_FETCH||!file.empty()){
                    if(id==ID_BENCH_RUN&& !fs::is_regular_file(file))
                        throw std::runtime_error("Download data or load the CPV-1 pack before running.");
                    auto b=id==ID_BENCH_FETCH?fetch(stop,notify):read_file(file,pack_size());
                    verify_pack(b);
                    if(stop.stop_requested())throw Cancelled{};
                    if(id==ID_BENCH_FETCH&&!cache.empty()){
                        try{
                            fs::create_directories(cache.parent_path());
                            write_file(cache,b);
                            j->cached=true;
                        }catch(const std::exception&){ /* Memory-only session remains available. */ }
                    }
                    active=std::make_shared<Bytes>(std::move(b));
                    j->data=active;
                }
                if(id==ID_BENCH_RUN)j->result=run(active?View(*active):View{},cfg,stop,notify);
            }catch(const Cancelled&){j->stopped=true;}
            catch(const std::exception& e){
                if(stop.stop_requested())j->stopped=true;
                else j->error=wide(e.what());
            }catch(...){j->error=L"Unable to finish the benchmark.";}
            j->finished=true;
        });
        job=std::move(next);
        if(!SetTimer(dlg,1,80,nullptr)){
            job.reset();throw std::runtime_error("Cannot start progress timer.");
        }
        controls();
        SetFocus(GetDlgItem(dlg,ID_BENCH_STOP));
    }
    void tick(){
        if(!job)return;
        Progress p;
        {
            std::lock_guard lock(job->guard);
            if(job->changed){p=job->progress;job->changed=false;}
        }
        if(p.total){
            auto fraction=1000ull*p.done/p.total;
            SendDlgItemMessageW(dlg,ID_BENCH_PROGRESS,PBM_SETPOS,WPARAM(fraction),0);
            if(!job->thread.get_stop_token().stop_requested())
                status(wide(p.activity)+L"     "+std::to_wstring(fraction/10)+L"%"+
                    (p.pass>1?L"    Pass "+std::to_wstring(p.pass):L""));
            if(p.pass)rows(p.rows,p.pass>1);
        }
        if(!job->finished)return;
        KillTimer(dlg,1);
        auto completed=std::move(job);
        completed->thread.join();
        if(closing){EndDialog(dlg,IDCANCEL);return;}
        if(completed->data){data=completed->data;text(ID_BENCH_PACK,L"CPV-1   /   SHA-256 verified");}
        if(completed->stopped)status(L"Stopped. No score recorded.");
        else if(!completed->error.empty())status(completed->error);
        else{
            SendDlgItemMessageW(dlg,ID_BENCH_PROGRESS,PBM_SETPOS,1000,0);
            if(completed->result){
                report=std::move(completed->result);
                rows(report->rows,true);scores();
                status(report->config.mode==Mode::stress?
                    L"Stress test complete. Full passes: "+std::to_wstring(report->passes)+L". Last verified samples shown.":
                    L"Verified. Half a bar = reference speed. Peak includes the whole viewer. Save JSON for comparison.");
            }else status(completed->cached?L"Data verified and saved locally. Ready to run.":L"Data verified and loaded for this session.");
        }
        controls();
        SetFocus(GetDlgItem(dlg,ID_BENCH_RUN));
    }
    void stop(bool exit){
        if(!job){if(exit)EndDialog(dlg,IDCANCEL);return;}
        closing|=exit;
        job->thread.request_stop();enable(ID_BENCH_STOP,false);
        status(L"Stopping after the current decode...");
    }
    void save(){
        DWORD index=1;
        auto file=choose(dlg,L"JSON report\0*.json\0Text report\0*.txt\0CSV table\0*.csv\0\0",index,true);
        if(file.empty())return;
        auto ext=file.extension().wstring();
        auto type=_wcsicmp(ext.c_str(),L".txt")==0?Output::text:_wcsicmp(ext.c_str(),L".csv")==0?Output::csv:Output::json;
        if(type==Output::json&&_wcsicmp(ext.c_str(),L".json")!=0)
            throw std::runtime_error("Choose .json, .csv or .txt for the report.");
        auto s=serialize(*report,type);
        write_file(file,View(reinterpret_cast<const std::uint8_t*>(s.data()),s.size()));
        status(L"Report saved.");
    }
    void compare(){
        DWORD index=1;
        auto file=choose(dlg,L"CPV-1 JSON report\0*.json\0\0",index);
        if(file.empty())return;
        auto b=read_file(file,128*1024);
        previous=read_comparison({reinterpret_cast<const char*>(b.data()),b.size()},*report);
        rows(report->rows,true);
        status(L"Previous: "+wide(previous->version)+L"   /   "+wide(threads[unsigned(previous->config.execution)])+
            L"   /   "+wide(simd[unsigned(previous->config.isa)])+L". Change compares throughput. Positive is faster.");
    }
};
INT_PTR CALLBACK proc(HWND dlg,UINT msg,WPARAM w,LPARAM l)try{
    auto* s=reinterpret_cast<Dialog*>(GetWindowLongPtrW(dlg,DWLP_USER));
    if(msg==WM_INITDIALOG){
        s=reinterpret_cast<Dialog*>(l);
        SetWindowLongPtrW(dlg,DWLP_USER,l);
        s->dlg=dlg;s->init();return TRUE;
    }
    if(!s)return FALSE;
    if(msg==WM_SETTINGCHANGE||msg==WM_SYSCOLORCHANGE){s->palette();return FALSE;}
    if(msg==WM_NOTIFY&&l&&reinterpret_cast<NMHDR*>(l)->hwndFrom==s->list&&
        reinterpret_cast<NMHDR*>(l)->code==NM_CUSTOMDRAW){
        SetWindowLongPtrW(dlg,DWLP_MSGRESULT,s->draw(*reinterpret_cast<NMLVCUSTOMDRAW*>(l)));
        return TRUE;
    }
    if(msg==WM_CLOSE){s->stop(true);return TRUE;}
    if(msg==WM_TIMER&&w==1){s->tick();return TRUE;}
    if(msg==ui::dpi_changed){PostMessageW(dlg,ui::refresh,0,0);return FALSE;}
    if(msg==ui::refresh){s->icons.apply(dlg,ui::dpi_for(dlg));s->size_columns();return TRUE;}
    if(msg==WM_COMMAND){
        int id=LOWORD(w);
        switch(id){
        case ID_BENCH_MODE:
            if(HIWORD(w)==CBN_SELCHANGE){
                if(s->selection(id)!=unsigned(Mode::custom))
                    for(int i=ID_BENCH_PHOTOS;i<ID_BENCH_FIRST+10;++i)CheckDlgButton(dlg,i,BST_CHECKED);
                s->controls();
            }
            return TRUE;
        case ID_BENCH_FETCH:case ID_BENCH_LOAD:case ID_BENCH_RUN:s->start(id);return TRUE;
        case ID_BENCH_STOP:s->stop(false);return TRUE;
        case IDCANCEL:s->stop(true);return TRUE;
        case ID_BENCH_SAVE:if(!s->job&&s->report)s->save();return TRUE;
        case ID_BENCH_COMPARE:if(!s->job&&s->report)s->compare();return TRUE;
        }
    }
    return FALSE;
}catch(const std::exception& e){
    if(msg==WM_INITDIALOG)EndDialog(dlg,-1);
    else SetDlgItemTextW(dlg,ID_BENCH_STATUS,wide(e.what()).c_str());
    return TRUE;
}catch(...){EndDialog(dlg,-1);return TRUE;}
}
bool show(HWND owner){
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS};
    if(!InitCommonControlsEx(&init))return false;
    Dialog s;
    return DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(ID_BENCH_DIALOG),owner,proc,reinterpret_cast<LPARAM>(&s))!=-1;
}
}
