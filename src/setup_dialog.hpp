#pragma once
#include "install_engine.hpp"
#include "dialog_style.hpp"
#include <cwchar>
#include <windows.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <cstring>
#include <vector>

#ifdef _MSC_VER
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace cpv::install::wizard {
inline void initialize_controls(){
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES};
    if(!InitCommonControlsEx(&controls))
        throw std::runtime_error("Cannot initialize setup list controls, Windows error "+std::to_string(GetLastError()));
}

inline constexpr wchar_t title[]=L"Classic Photo Viewer Setup";
enum class DefaultChoice { viewer, other, unknown };
// Setup has already succeeded. Closing this window must be equivalent
// to Done, even if the system did not accept every requested default.
inline constexpr int done_id=1001,check_id=1002;
template<class Show>
bool finish_defaults(bool russian,bool launched,const std::wstring& other,
                     const std::wstring& unknown,Show show){
    const TASKDIALOG_BUTTON buttons[]{
        {done_id,russian?L"Готово":L"Done"},
        {check_id,russian?L"Проверить ещё раз":L"Check again"}
    };
    std::wstring details;
    if(!other.empty()){
        details=russian?L"Назначены другие приложения:":L"Other apps are the default for:";
        details+=other;
    }
    if(!unknown.empty()){
        if(!details.empty())details+=L"\n\n";
        details+=russian?L"Не удалось проверить:":L"Could not verify:";
        details+=unknown;
    }
    TASKDIALOGCONFIG dialog{};
    dialog.cbSize=sizeof(dialog);
    dialog.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION;
    dialog.pszWindowTitle=title;
    dialog.pszMainInstruction=russian?L"Classic Photo Viewer установлен":L"Classic Photo Viewer is installed";
    dialog.pszContent=launched
        ?(russian?L"В параметрах Windows можно выбрать нужные типы файлов. Остальные можно оставить как есть."
                 :L"Choose the file types you want in Windows Settings. You can leave the others unchanged.")
        :(russian?L"При желании выберите типы файлов в разделе «Параметры» → «Приложения» → «Приложения по умолчанию»."
                 :L"To choose file types later, open Settings > Apps > Default apps.");
    dialog.pszExpandedInformation=details.c_str();
    dialog.pszCollapsedControlText=russian?L"Показать типы файлов":L"Show file types";
    dialog.pszExpandedControlText=russian?L"Скрыть типы файлов":L"Hide file types";
    dialog.pButtons=buttons;
    dialog.cButtons=2;
    dialog.nDefaultButton=done_id;
    return show(dialog)==check_id;
}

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
    ui::Layout layout;
};
inline constexpr int heading_id=200,folder_label=201,folder_path=202,thumbnail_id=204,thumbnail_note=205,
    formats_label=210,formats_list=211,select_all=212,clear_all=213,back_id=214,
    next_id=215,browse_id=216,folder_status=217,remove_id=101,step_id=218,count_id=219;
inline void selection_count(HWND w){
    const auto list=GetDlgItem(w,formats_list);
    const int total=ListView_GetItemCount(list);
    int selected=0;
    for(int i=0;i<total;++i)if(ListView_GetCheckState(list,i))++selected;
    wchar_t label[64]{};
    std::swprintf(label,64,L"%d of %d selected",selected,total);
    SetDlgItemTextW(w,count_id,label);
}
inline void columns(HWND w,const ui::Layout& u){
    auto list=GetDlgItem(w,formats_list);
    RECT r{};GetClientRect(list,&r);
    const int first=u.px(117);
    ListView_SetColumnWidth(list,0,first);
    ListView_SetColumnWidth(list,1,std::max<int>(1,r.right-first-u.px(20)));
}
inline bool arrange(HWND w,SetupDialog& state,int dpi=0){
    auto& u=state.layout;
    if(!u.apply(w,heading_id,31,dpi))return false;
    u.place(w,step_id,370,10,96,19);
    u.place(w,folder_label,10,47,456,19);
    u.place(w,folder_path,10,72,325,25);
    u.button(w,browse_id,u.right,72);
    u.place(w,folder_status,10,105,456,26);
    u.place(w,thumbnail_id,10,149,456,22);
    u.place(w,thumbnail_note,29,176,437,36);
    u.button(w,next_id,212);u.button(w,remove_id,10);
    u.place(w,formats_label,10,36,456,21);
    u.place(w,formats_list,10,60,456,118);
    u.button(w,select_all,10,191);u.button(w,clear_all,140,191);
    u.place(w,count_id,269,195,197,20);
    u.button(w,back_id,82);u.button(w,IDOK,212);u.button(w,IDCANCEL,u.right);
    columns(w,u);
    return true;
}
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
    for(int id:{formats_label,formats_list,select_all,clear_all,back_id,IDOK,count_id})
        ShowWindow(GetDlgItem(window,id),formats?SW_SHOW:SW_HIDE);
    SetDlgItemTextW(window,step_id,formats?L"Step 2 of 2":L"Step 1 of 2");
    if(formats){selection_count(window);columns(window,state.layout);}
    SetDlgItemTextW(window,heading_id,formats?L"File associations":state.heading.c_str());
    SendMessageW(window,DM_SETDEFID,formats?IDOK:next_id,0);
    SendMessageW(window,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetDlgItem(window,formats?formats_list:next_id)),TRUE);
}
inline bool populate_formats(HWND list,const cpv::install::AssociationSet& selected){
    if(!list)return false;
    ListView_SetExtendedListViewStyle(list,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
    LVCOLUMNW column{};column.mask=LVCF_WIDTH;column.cx=100;
    if(ListView_InsertColumn(list,0,&column)<0||ListView_InsertColumn(list,1,&column)<0)return false;
    int i=0;
    for(const auto& format:cpv::registered_formats){
        std::wstring label(format.extension),description(format.description);
        LVITEMW row{};row.mask=LVIF_TEXT;row.iItem=i;row.pszText=label.data();
        if(ListView_InsertItem(list,&row)!=i)return false;
        ListView_SetItemText(list,i,1,description.data());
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
        auto control=[&](const wchar_t* kind,const wchar_t* text,DWORD style,int id){
            auto child=CreateWindowExW(0,kind,text,WS_CHILD|WS_VISIBLE|style,0,0,1,1,window,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
            if(!child)state->failed=true;
            return child;
        };
        control(L"STATIC",state->heading.c_str(),SS_LEFT,heading_id);
        control(L"STATIC",L"",SS_RIGHT,step_id);
        control(L"STATIC",L"",SS_OWNERDRAW,ui::rule_id);
        control(L"STATIC",L"",SS_RIGHT,count_id);
        control(L"STATIC",L"Installation folder for all users",SS_LEFT,folder_label);
        const bool locked=state->previous.has_value()&&!state->migrating;
        auto path=control(L"EDIT",state->location.c_str(),WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP|(locked?ES_READONLY:0),folder_path);
        SendMessageW(path,EM_SETLIMITTEXT,200,0);
        auto browse=control(L"BUTTON",L"Browse...",BS_PUSHBUTTON|WS_TABSTOP,browse_id);
        EnableWindow(browse,!locked);
        control(L"STATIC",L"Administrator approval is required.",SS_LEFT,folder_status);
        auto thumbnail=control(L"BUTTON",L"Windows thumbnails",BS_AUTOCHECKBOX|WS_TABSTOP,thumbnail_id);
        SendDlgItemMessageW(window,thumbnail_id,BM_SETCHECK,state->thumbnail&&(!state->previous||state->previous->thumbnails),0);
        EnableWindow(thumbnail,state->thumbnail);
        control(L"STATIC",L"Existing thumbnail providers will be preserved.",SS_LEFT,thumbnail_note);
        control(L"BUTTON",L"Next",BS_DEFPUSHBUTTON|WS_TABSTOP,next_id);
        auto remove=control(L"BUTTON",L"Uninstall",BS_PUSHBUTTON|WS_TABSTOP,remove_id);
        EnableWindow(remove,locked);
        control(L"STATIC",L"Select file types to register. Confirm default apps in Windows Settings.",SS_LEFT,formats_label);
        auto list=control(WC_LISTVIEWW,L"",WS_TABSTOP|WS_BORDER|LVS_REPORT|LVS_NOCOLUMNHEADER|LVS_SINGLESEL|LVS_SHOWSELALWAYS,formats_list);
        try{
            if(!populate_formats(list,state->previous?state->previous->selected_formats:cpv::install::all_associations()))
                state->failed=true;
        }catch(...){state->failed=true;}
        control(L"BUTTON",L"Select all",BS_PUSHBUTTON|WS_TABSTOP,select_all);
        control(L"BUTTON",L"Clear all",BS_PUSHBUTTON|WS_TABSTOP,clear_all);
        control(L"BUTTON",L"Back",BS_PUSHBUTTON|WS_TABSTOP,back_id);
        control(L"BUTTON",L"Install",BS_PUSHBUTTON|WS_TABSTOP,IDOK);
        control(L"BUTTON",L"Cancel",BS_PUSHBUTTON|WS_TABSTOP,IDCANCEL);
        if(!state->failed&&!arrange(window,*state))state->failed=true;
        if(!elevated()){
            SendDlgItemMessageW(window,IDOK,BCM_SETSHIELD,0,TRUE);
            SendDlgItemMessageW(window,remove_id,BCM_SETSHIELD,0,TRUE);
        }
        if(state->failed){EndDialog(window,-1);return TRUE;}
        show_page(window,*state,false);
        return FALSE;
    }
    if(message==WM_DRAWITEM)return ui::divider(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));
    if(message==ui::dpi_changed){PostMessageW(window,ui::refresh,0,0);return FALSE;}
    if(message==ui::refresh&&state)return arrange(window,*state);
    if(message==WM_NOTIFY&&state&&state->on_formats&&lp){
        auto* n=reinterpret_cast<NMHDR*>(lp);
        if(n->idFrom==formats_list&&n->code==LVN_ITEMCHANGED)selection_count(window);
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
    DLGTEMPLATE dialog{};dialog.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_SETFONT|DS_CENTER;dialog.cx=272;dialog.cy=138;
    std::vector<std::uint8_t> bytes(sizeof(dialog));std::memcpy(bytes.data(),&dialog,sizeof(dialog));
    auto word=[&](WORD value){bytes.push_back(static_cast<std::uint8_t>(value));bytes.push_back(static_cast<std::uint8_t>(value>>8));};
    auto text=[&](std::wstring_view value){for(auto c:value)word(static_cast<WORD>(c));word(0);};
    word(0);word(0);text(title);word(9);text(L"Segoe UI");
    return bytes;
}
}
