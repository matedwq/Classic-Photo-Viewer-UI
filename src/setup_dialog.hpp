#pragma once
#include "install_engine.hpp"
#include <windows.h>
#include <commctrl.h>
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
struct SetupDialog {
    cpv::install::Request* request{};
    std::optional<cpv::install::InstalledOptions> previous;
    bool thumbnail{},failed{},on_formats{};
    std::wstring heading,location;
    HFONT heading_font{};
    ~SetupDialog(){if(heading_font)DeleteObject(heading_font);}
};
inline constexpr int heading_id=200,folder_label=201,folder_path=202,thumbnail_id=204,thumbnail_note=205,
    formats_label=210,formats_list=211,select_all=212,clear_all=213,back_id=214,
    next_id=215,remove_id=101;
inline void show_page(HWND window,SetupDialog& state,bool formats){
    state.on_formats=formats;
    for(int id:{folder_label,folder_path,thumbnail_id,thumbnail_note,next_id,remove_id})
        ShowWindow(GetDlgItem(window,id),formats?SW_HIDE:SW_SHOW);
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
    ListView_SetItemState(list,0,LVIS_FOCUSED|LVIS_SELECTED,LVIS_FOCUSED|LVIS_SELECTED);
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
        control(L"STATIC",L"Install for the current user:",SS_LEFT,folder_label,14,35,312,12);
        control(L"STATIC",state->location.c_str(),SS_LEFT|SS_NOPREFIX,folder_path,14,50,312,28);
        auto thumbnail=control(L"BUTTON",L"Windows thumbnails",BS_AUTOCHECKBOX|WS_TABSTOP,thumbnail_id,14,90,312,14);
        SendDlgItemMessageW(window,thumbnail_id,BM_SETCHECK,state->thumbnail&&(!state->previous||state->previous->thumbnails),0);
        EnableWindow(thumbnail,state->thumbnail);
        control(L"STATIC",L"Existing thumbnail providers will be preserved.",SS_LEFT,thumbnail_note,14,110,312,26);
        control(L"BUTTON",L"Next",BS_DEFPUSHBUTTON|WS_TABSTOP,next_id,188,222,66,16);
        auto remove=control(L"BUTTON",L"Uninstall",BS_PUSHBUTTON|WS_TABSTOP,remove_id,14,222,66,16);
        EnableWindow(remove,state->previous.has_value());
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
        if(state->failed){EndDialog(window,-1);return TRUE;}
        show_page(window,*state,false);
        return FALSE;
    }
    if(message==WM_COMMAND&&state){
        const auto id=LOWORD(wp);
        if(id==IDCANCEL){EndDialog(window,IDCANCEL);return TRUE;}
        if(!state->on_formats){
            if(id==next_id||id==IDOK){show_page(window,*state,true);return TRUE;}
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
