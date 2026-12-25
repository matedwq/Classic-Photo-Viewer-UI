#pragma once
#include "setup_dialog.hpp"
#include "dialog_geometry.hpp"
#include "native_window_capture.hpp"

namespace wizard_test {
using namespace cpv::install;
using namespace cpv::install::wizard;

struct Probe : SetupDialog {
    bool cancel{};
    const char* failure="Wizard did not exercise both pages";
};

inline INT_PTR CALLBACK dispatch(HWND window,UINT message,WPARAM wp,LPARAM lp){
    if(message==WM_INITDIALOG){
        const auto value=setup_dialog(window,message,wp,lp);
        if(!PostMessageW(window,WM_APP+1,0,0))EndDialog(window,-1);
        return value;
    }
    if(message!=WM_APP+1)return setup_dialog(window,message,wp,lp);
    auto& probe=*static_cast<Probe*>(reinterpret_cast<SetupDialog*>(GetWindowLongPtrW(window,DWLP_USER)));
    auto check=[&](bool ok,const char* text){if(!ok)throw text;};
    auto click=[&](int id){SendDlgItemMessageW(window,id,BM_CLICK,0,0);};
    auto visible=[&](int id){return (GetWindowLongPtrW(GetDlgItem(window,id),GWL_STYLE)&WS_VISIBLE)!=0;};
    auto screenshot=[&](const wchar_t* name){
        if(probe.cancel)return;
        std::filesystem::create_directories(L"install-qualification");
        cpv::test_capture::capture(window,std::filesystem::path(L"install-qualification")/name,
            [](bool ok,const char* label){if(!ok)throw label;});
    };
    try{
        check(visible(next_id)&&!visible(formats_list),"First page visibility");
        check(!visible(remove_id),"Fresh install has no uninstall action");
        check(visible(browse_id)&&IsWindowEnabled(GetDlgItem(window,browse_id)),"folder picker visible");
        auto grid=[&]{
            cpv::dialog_test::matrix(window,heading_id,IDCANCEL,[&](int d){return arrange(window,probe,d);},check);
        };
        grid();
        screenshot(L"folder.bmp");
        wchar_t original[256]{};GetDlgItemTextW(window,folder_path,original,256);
        check(probe.location==original,"Program Files default");
        SetDlgItemTextW(window,folder_path,L"..\\relative");click(next_id);
        check(visible(next_id)&&!visible(formats_list),"invalid path cannot advance");
        const wchar_t chosen[]=L"C:\\Program Files\\CPV Test \u0424\u043e\u0442\u043e";
        SetDlgItemTextW(window,folder_path,chosen);click(next_id);
        const auto list=GetDlgItem(window,formats_list);
        check(visible(formats_list)&&visible(back_id)&&visible(IDOK)&&visible(IDCANCEL)&&!visible(next_id),"Second page actions");
        check(Header_GetItemCount(ListView_GetHeader(list))==2,"Aligned extension and description in one scrolling list");
        const auto count=static_cast<int>(cpv::registered_formats.size());
        check(ListView_GetItemCount(list)==count,"Association inventory");
        int jpg=-1;
        for(int i=0;i<count;++i){
            check(ListView_GetCheckState(list,i)!=FALSE,"Initially checked");
            if(cpv::registered_formats[i].extension==L".jpg")jpg=i;
        }
        auto count_text=[&]{wchar_t t[80]{};GetDlgItemTextW(window,count_id,t,80);return std::wstring(t);};
        const auto count_suffix=L" of "+std::to_wstring(count)+L" selected";
        check(count_text()==std::to_wstring(count)+count_suffix,"Initial format count");
        grid();
        screenshot(L"associations.bmp");
        check(ListView_EnsureVisible(list,count-1,FALSE)!=FALSE,"last extension reachable by scrolling");
        check(jpg>=0,"Missing JPG entry");
        click(clear_all);
        for(int i=0;i<count;++i)check(!ListView_GetCheckState(list,i),"Clear all");
        check(count_text()==L"0"+count_suffix,"Cleared count");
        click(select_all);
        for(int i=0;i<count;++i)check(ListView_GetCheckState(list,i)!=FALSE,"Select all");
        click(clear_all);
        ListView_SetCheckState(list,jpg,TRUE);
        check(count_text()==L"1"+count_suffix,"One selection count");
        click(back_id);
        check(!visible(formats_list)&&visible(next_id),"Back to folder");
        GetDlgItemTextW(window,folder_path,original,256);
        check(std::wstring_view(original)==chosen,"custom Unicode folder after Back");
        click(next_id);
        for(int i=0;i<count;++i)check((ListView_GetCheckState(list,i)!=FALSE)==(i==jpg),"Selection after Back");
        probe.failure=nullptr;
        click(probe.cancel?IDCANCEL:IDOK);
    }catch(const char* error){probe.failure=error;EndDialog(window,-1);}
    catch(...){probe.failure="Wizard screenshot failed";EndDialog(window,-1);}
    return TRUE;
}

inline void check_defaults(){
    AssociationSet selected;
    int queries=0,opens=0,prompts=0;
    auto query=[&](const std::wstring& ext){
        ++queries;
        if(queries>2)return DefaultChoice::viewer;
        return ext==L".jpg"?DefaultChoice::other:DefaultChoice::unknown;
    };
    auto open=[&]{++opens;};
    auto retry=[&](const std::wstring& other,const std::wstring& unknown){
        if(other!=L" .jpg"||unknown!=L" .avif")throw std::runtime_error("Incorrect pending file types");
        return ++prompts==1;
    };
    review_defaults(selected,query,open,retry);
    if(queries||opens||prompts)throw std::runtime_error("Empty selection opened Settings");
    for(std::size_t i=0;i<cpv::registered_formats.size();++i){
        const auto ext=cpv::registered_formats[i].extension;
        selected.set(i,ext==L".jpg"||ext==L".avif");
    }
    review_defaults(selected,query,open,retry);
    review_defaults(selected,query,open,retry);
    if(queries!=6||opens!=1||prompts!=1)throw std::runtime_error("Recheck or all-default behavior");
    queries=0;
    review_defaults(selected,query,open,retry);
    if(queries!=2||opens!=2||prompts!=2)throw std::runtime_error("Dismissal reopened Settings");
}

inline HRESULT CALLBACK finish_action(HWND w,UINT event,WPARAM,LPARAM,LONG_PTR data){
    if(event==TDN_CREATED)PostMessageW(w,TDM_CLICK_BUTTON,static_cast<WPARAM>(data),0);
    return S_OK;
}

inline void check_finish(){
    for(bool russian:{false,true})for(int button:{done_id,check_id,IDCANCEL}){
        bool retry=finish_defaults(russian,button!=IDCANCEL,L" .jpg",L" .avif",[&](TASKDIALOGCONFIG& dialog){
            std::wstring text=dialog.pszExpandedInformation;
            if(dialog.nDefaultButton!=done_id||dialog.cButtons!=2||dialog.pButtons[0].nButtonID!=done_id||
               std::wstring(dialog.pButtons[0].pszButtonText)!=(russian?L"Готово":L"Done")||
               text.find(L".jpg")==text.npos||text.find(L".avif")==text.npos||
               (dialog.dwFlags&TDF_EXPANDED_BY_DEFAULT)||!(dialog.dwFlags&TDF_ALLOW_DIALOG_CANCELLATION))
                throw std::runtime_error("Completion dialog defaults");
            if(button==IDCANCEL)return IDCANCEL;
            dialog.pfCallback=finish_action;
            dialog.lpCallbackData=button;
            int chosen{};
            if(FAILED(TaskDialogIndirect(&dialog,&chosen,nullptr,nullptr))||chosen!=button)
                throw std::runtime_error("Completion dialog button");
            return chosen;
        });
        if(retry!=(button==check_id))throw std::runtime_error("Unexpected default-app recheck");
    }
}

inline void run(){
    check_defaults();
    initialize_controls();
    check_finish();
    const auto bytes=window_template();
    for(bool cancel:{false,true}){
        Request request;
        Probe probe;
        probe.request=&request;probe.cancel=cancel;probe.thumbnail=true;
        probe.heading=L"Classic Photo Viewer 0.0.8 (x64)";probe.location=L"C:\\Program Files\\ClassicPhotoViewer";
        const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),
            reinterpret_cast<const DLGTEMPLATE*>(bytes.data()),nullptr,dispatch,
            reinterpret_cast<LPARAM>(static_cast<SetupDialog*>(&probe)));
        if(probe.failure)throw std::runtime_error(probe.failure);
        if(cancel){
            if(result!=IDCANCEL||request.action!=Action::interactive||request.selected_formats)
                throw std::runtime_error("Cancel changed installation intent");
        }else if(result!=IDOK||request.action!=Action::install||!request.selected_formats||
            request.directory!=L"C:\\Program Files\\CPV Test \u0424\u043e\u0442\u043e"||request.selected_formats->count()!=1||!request.thumbnails.value_or(false))
            throw std::runtime_error("Incorrect wizard installation request");
    }
}
}
