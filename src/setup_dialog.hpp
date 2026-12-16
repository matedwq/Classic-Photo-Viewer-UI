#pragma once
#include "install_engine.hpp"
#include <windows.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <cstring>
#include <vector>

#ifdef _MSC_VER
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace cpv::install::wizard {
inline void initialize_controls(){
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES};
    if(!InitCommonControlsEx(&controls))
        throw std::runtime_error("Cannot initialize setup list controls, Windows error "+std::to_string(GetLastError()));
}

inline constexpr wchar_t title[]=L"Classic Photo Viewer Setup";
enum class DefaultChoice { viewer, other, unknown };
// Query only selected formats in the original process. Retry rechecks the
// effective defaults without reopening Settings or changing UserChoice.
template<class Query,class Open,class Retry>
void review_defaults(const AssociationSet& selected,Query query,Open open,Retry retry){
    bool first=true;
    while(selected.any()){
        std::wstring pending,unknown;
        for(std::size_t i=0;i<cpv::registered_formats.size();++i){
            if(!selected.test(i))continue;
            const auto ext=std::wstring(cpv::registered_formats[i].extension);
            const auto result=query(ext);
            if(result==DefaultChoice::unknown)unknown+=L" "+ext;
            if(result==DefaultChoice::other)pending+=L" "+ext;
        }
        if(pending.empty()&&unknown.empty())return;
        if(first){open();first=false;}
        if(!retry(pending,unknown))return;
    }
}
struct SetupDialog {
    cpv::install::Request* request{};
    std::optional<cpv::install::InstalledOptions> previous;
    bool thumbnail{},failed{},on_formats{},migrating{};
    std::wstring heading,location;
    HFONT heading_font{};
    ~SetupDialog(){if(heading_font)DeleteObject(heading_font);}
};
inline constexpr int heading_id=200,folder_label=201,folder_path=202,thumbnail_id=204,thumbnail_note=205,
    formats_label=210,formats_list=211,select_all=212,clear_all=213,back_id=214,
    next_id=215,browse_id=216,folder_status=217,remove_id=101;
inline void choose_folder(HWND window){
    IFileOpenDialog* picker=nullptr;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&picker))))
        throw std::runtime_error("Folder picker unavailable");
    struct Close{IFileOpenDialog* p;~Close(){p->Release();}} close{picker};
    DWORD options{};
    if(FAILED(picker->GetOptions(&options))||FAILED(picker->SetOptions(options|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT)))
        throw std::runtime_error("Cannot configure folder picker");
    picker->SetTitle(L"Choose installation folder");
    wchar_t path[202]{};GetDlgItemTextW(window,folder_path,path,202);
    IShellItem* start=nullptr;
    auto folder=std::filesystem::path(path);
    if(!std::filesystem::is_directory(folder))folder=folder.parent_path();
    if(SUCCEEDED(SHCreateItemFromParsingName(folder.c_str(),nullptr,IID_PPV_ARGS(&start)))){
        picker->SetFolder(start);start->Release();
    }
    const auto hr=picker->Show(window);
    if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))return;
    IShellItem* item=nullptr;
    if(FAILED(hr)||FAILED(picker->GetResult(&item)))throw std::runtime_error("No folder selected");
    PWSTR name=nullptr;auto result=item->GetDisplayName(SIGDN_FILESYSPATH,&name);item->Release();
    if(FAILED(result)||!name)throw std::runtime_error("No filesystem folder selected");
    const bool valid=wcslen(name)<=200;
    if(valid)SetDlgItemTextW(window,folder_path,name);
    CoTaskMemFree(name);if(!valid)throw std::runtime_error("Folder name too long");
    SetDlgItemTextW(window,folder_status,L"Administrator approval is required.");
}
inline void show_page(HWND window,SetupDialog& state,bool formats){
    state.on_formats=formats;
    for(int id:{folder_label,folder_path,browse_id,folder_status,thumbnail_id,thumbnail_note,next_id})
        ShowWindow(GetDlgItem(window,id),formats?SW_HIDE:SW_SHOW);
    ShowWindow(GetDlgItem(window,remove_id),!formats&&state.previous&&!state.migrating?SW_SHOW:SW_HIDE);
    for(int id:{formats_label,formats_list,select_all,clear_all,back_id,IDOK})
        ShowWindow(GetDlgItem(window,id),formats?SW_SHOW:SW_HIDE);
    SetDlgItemTextW(window,heading_id,formats?L"File associations":state.heading.c_str());
    SendMessageW(window,DM_SETDEFID,formats?IDOK:next_id,0);
    SendMessageW(window,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetDlgItem(window,formats?formats_list:next_id)),TRUE);
}
inline bool populate_formats(HWND list,const cpv::install::AssociationSet& selected){
    if(!list)return false;
    ListView_SetExtendedListViewStyle(list,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
    RECT client{};GetClientRect(list,&client);
    LVCOLUMNW column{};column.mask=LVCF_WIDTH;column.cx=client.right-GetSystemMetrics(SM_CXVSCROLL)-4;
    if(ListView_InsertColumn(list,0,&column)<0)return false;
    int i=0;
    for(const auto& format:cpv::registered_formats){
        std::wstring label(format.extension);label+=L"    ";label+=format.description;
        LVITEMW row{};row.mask=LVIF_TEXT;row.iItem=i;row.pszText=label.data();
        if(ListView_InsertItem(list,&row)!=i)return false;
        ListView_SetCheckState(list,i,selected.test(i));
        if((ListView_GetCheckState(list,i)!=FALSE)!=selected.test(i))return false;
        ++i;
    }
    ListView_SetItemState(list,0,LVIS_FOCUSED,LVIS_FOCUSED|LVIS_SELECTED);
    return true;
}
inline INT_PTR CALLBACK setup_dialog(HWND window,UINT message,WPARAM wp,LPARAM lp){
    auto* state=reinterpret_cast<SetupDialog*>(GetWindowLongPtrW(window,DWLP_USER));
    if(message==WM_INITDIALOG){
        state=reinterpret_cast<SetupDialog*>(lp);SetWindowLongPtrW(window,DWLP_USER,reinterpret_cast<LONG_PTR>(state));
        const auto font=reinterpret_cast<HFONT>(SendMessageW(window,WM_GETFONT,0,0));
        auto control=[&](const wchar_t* kind,const wchar_t* text,DWORD style,int id,int x,int y,int width,int height){
            RECT r{x,y,x+width,y+height};MapDialogRect(window,&r);
            auto child=CreateWindowExW(0,kind,text,WS_CHILD|WS_VISIBLE|style,r.left,r.top,r.right-r.left,r.bottom-r.top,window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
            if(!child){state->failed=true;return HWND{};}SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return child;
        };
        auto heading=control(L"STATIC",state->heading.c_str(),SS_LEFT,heading_id,14,12,312,18);
        LOGFONTW lf{};if(font&&GetObjectW(font,sizeof(lf),&lf)){lf.lfWeight=FW_BOLD;state->heading_font=CreateFontIndirectW(&lf);if(state->heading_font)SendMessageW(heading,WM_SETFONT,reinterpret_cast<WPARAM>(state->heading_font),TRUE);}
        control(L"STATIC",L"Installation folder for all users",SS_LEFT,folder_label,14,35,312,12);
        const bool locked=state->previous.has_value()&&!state->migrating;
        auto path=control(L"EDIT",state->location.c_str(),WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP|(locked?ES_READONLY:0),folder_path,14,52,238,16);
        SendMessageW(path,EM_SETLIMITTEXT,200,0);
        auto browse=control(L"BUTTON",L"Browse...",BS_PUSHBUTTON|WS_TABSTOP,browse_id,258,51,68,18);
        EnableWindow(browse,!locked);
        control(L"STATIC",L"Administrator approval is required.",SS_LEFT,folder_status,14,72,312,16);
        auto thumbnail=control(L"BUTTON",L"Windows thumbnails",BS_AUTOCHECKBOX|WS_TABSTOP,thumbnail_id,14,90,312,14);
        SendDlgItemMessageW(window,thumbnail_id,BM_SETCHECK,state->thumbnail&&(!state->previous||state->previous->thumbnails),0);
        EnableWindow(thumbnail,state->thumbnail);
        control(L"STATIC",L"Existing thumbnail providers will be preserved.",SS_LEFT,thumbnail_note,14,110,312,26);
        control(L"BUTTON",L"Next",BS_DEFPUSHBUTTON|WS_TABSTOP,next_id,188,222,66,16);
        auto remove=control(L"BUTTON",L"Uninstall",BS_PUSHBUTTON|WS_TABSTOP,remove_id,14,222,66,16);
        EnableWindow(remove,locked);
        control(L"STATIC",L"Select file types to register. Confirm default apps in Windows Settings.",SS_LEFT,formats_label,14,32,312,23);
        auto list=control(WC_LISTVIEWW,L"",WS_TABSTOP|WS_BORDER|LVS_REPORT|LVS_NOCOLUMNHEADER|LVS_SINGLESEL|LVS_SHOWSELALWAYS,formats_list,14,56,312,132);
        try{
            if(!populate_formats(list,state->previous?state->previous->selected_formats:cpv::install::all_associations()))
                state->failed=true;
        }catch(...){state->failed=true;}
        control(L"BUTTON",L"Select all",BS_PUSHBUTTON|WS_TABSTOP,select_all,14,194,66,16);
        control(L"BUTTON",L"Clear all",BS_PUSHBUTTON|WS_TABSTOP,clear_all,86,194,66,16);
        control(L"BUTTON",L"Back",BS_PUSHBUTTON|WS_TABSTOP,back_id,116,222,66,16);
        control(L"BUTTON",L"Install",BS_PUSHBUTTON|WS_TABSTOP,IDOK,188,222,66,16);
        control(L"BUTTON",L"Cancel",BS_PUSHBUTTON|WS_TABSTOP,IDCANCEL,260,222,66,16);
        if(!elevated()){
            SendDlgItemMessageW(window,IDOK,BCM_SETSHIELD,0,TRUE);
            SendDlgItemMessageW(window,remove_id,BCM_SETSHIELD,0,TRUE);
        }
        if(state->failed){EndDialog(window,-1);return TRUE;}
        show_page(window,*state,false);
        return FALSE;
    }
    if(message==WM_COMMAND&&state){
        const auto id=LOWORD(wp);
        if(id==IDCANCEL){EndDialog(window,IDCANCEL);return TRUE;}
        if(!state->on_formats){
            if(id==browse_id||id==next_id||id==IDOK){
                try{
                    if(id==browse_id){choose_folder(window);return TRUE;}
                    wchar_t path[202]{};GetDlgItemTextW(window,folder_path,path,202);
                    state->location=validate_destination(path).native();
                    SetDlgItemTextW(window,folder_status,L"Administrator approval is required.");
                    show_page(window,*state,true);
                }catch(...){
                    SetDlgItemTextW(window,folder_status,L"Choose a valid local folder (up to 200 characters).");
                    SetFocus(GetDlgItem(window,folder_path));
                }
                return TRUE;
            }
            if(id==remove_id&&state->previous){state->request->action=cpv::install::Action::uninstall;EndDialog(window,remove_id);return TRUE;}
            return FALSE;
        }
        if(id==back_id){show_page(window,*state,false);return TRUE;}
        auto list=GetDlgItem(window,formats_list);
        if(id==select_all||id==clear_all){
            for(int i=0;i<ListView_GetItemCount(list);++i){ListView_SetCheckState(list,i,(id==select_all));}
            return TRUE;
        }
        if(id==IDOK){
            cpv::install::AssociationSet chosen;
            if(ListView_GetItemCount(list)!=static_cast<int>(chosen.size())){state->failed=true;EndDialog(window,-1);return TRUE;}
            for(int i=0;i<static_cast<int>(chosen.size());++i)chosen.set(i,ListView_GetCheckState(list,i)!=FALSE);
            auto& request=*state->request;
            request.directory=state->location;
            request.action=cpv::install::Action::install;
            request.associations=chosen.any();request.associations_selected=true;
            request.selected_formats=chosen;
            request.thumbnails=state->thumbnail&&SendDlgItemMessageW(window,thumbnail_id,BM_GETCHECK,0,0)==BST_CHECKED;
            EndDialog(window,IDOK);return TRUE;
        }
    }
    if(message==WM_CLOSE){EndDialog(window,IDCANCEL);return TRUE;}
    return FALSE;
}
inline std::vector<std::uint8_t> window_template(){
    DLGTEMPLATE dialog{};dialog.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_SETFONT|DS_CENTER;dialog.cx=340;dialog.cy=252;
    std::vector<std::uint8_t> bytes(sizeof(dialog));std::memcpy(bytes.data(),&dialog,sizeof(dialog));
    auto word=[&](WORD value){bytes.push_back(static_cast<std::uint8_t>(value));bytes.push_back(static_cast<std::uint8_t>(value>>8));};
    auto text=[&](std::wstring_view value){for(auto c:value)word(static_cast<WORD>(c));word(0);};
    word(0);word(0);text(title);word(9);text(L"Segoe UI");
    return bytes;
}
}
