#include "diagnostic.hpp"
#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <algorithm>
#include <memory>
#include <thread>

namespace {
namespace fs=std::filesystem;
using namespace cpv::diagnostic;
using Paths=std::vector<fs::path>;
constexpr wchar_t title[]=L"Classic Photo Diagnostic 2";
constexpr int idFile=101,idFolder=102,idAction=103,idAll=104;
constexpr UINT complete=WM_APP+1;

// No overwrites, even when a file changed since the save dialog closed.
bool save(const fs::path& path,const Report& report) {
    if (_wcsicmp(path.extension().c_str(),L".txt")!=0 || report.text.size()>MAXDWORD) return false;
    HANDLE h=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (h==INVALID_HANDLE_VALUE) return false;
    DWORD n=0;
    bool ok=WriteFile(h,report.text.data(),static_cast<DWORD>(report.text.size()),&n,nullptr)
            && n==report.text.size() && FlushFileBuffers(h);
    return CloseHandle(h) && ok;
}

struct Release {
    void operator()(IUnknown* p) const noexcept {p->Release();}
};
fs::path choose(HWND owner,int kind) {
    const bool writing=kind==idAction;
    IFileDialog* raw=nullptr;
    if (FAILED(CoCreateInstance(writing?CLSID_FileSaveDialog:CLSID_FileOpenDialog,nullptr,
                                CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&raw)))) return {};
    std::unique_ptr<IFileDialog,Release> dialog(raw);
    DWORD flags=FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|FOS_NOCHANGEDIR|FOS_PATHMUSTEXIST|
                FOS_NODEREFERENCELINKS;
    if (writing) {
        static const COMDLG_FILTERSPEC filter{L"Текстовый отчёт",L"*.txt"};
        dialog->SetFileTypes(1,&filter);
        dialog->SetDefaultExtension(L"txt");
        dialog->SetFileName(L"ClassicPhotoDiagnostic.txt");
        dialog->SetTitle(L"Сохранить новый отчёт TXT");
    } else {
        flags|=kind==idFolder?FOS_PICKFOLDERS:FOS_FILEMUSTEXIST;
        dialog->SetTitle(kind==idFolder?L"Выберите папку с изображениями":L"Выберите изображение");
    }
    if (FAILED(dialog->SetOptions(flags)) || FAILED(dialog->Show(owner))) return {};
    IShellItem* selected=nullptr;
    if (FAILED(dialog->GetResult(&selected))) return {};
    std::unique_ptr<IShellItem,Release> item(selected);
    PWSTR name=nullptr;
    if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH,&name))) return {};
    std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> holder(name,CoTaskMemFree);
    return fs::path(name);
}

struct Window {
    HWND hwnd{},headline{},body{},all{},status{},file{},folder{},action{};
    HFONT normal{},bold{};
    int dpi=96;
    Progress progress;
    Report report;
    std::thread worker;
    bool closing=false,modal=false;
    ~Window() {
        progress.cancel=true;
        if (worker.joinable()) worker.join();
        DeleteObject(normal);
        DeleteObject(bold);
    }
    int scale(int x) const {return MulDiv(x,dpi,96);}
    HWND control(const wchar_t* type,const wchar_t* text,int x,int y,int w,int h,int id=0) {
        HWND c=CreateWindowExW(0,type,text,WS_CHILD|WS_VISIBLE|(id?WS_TABSTOP|(id==idAll?BS_AUTOCHECKBOX:BS_PUSHBUTTON):SS_LEFT),
                               scale(x),scale(y),scale(w),scale(h),hwnd,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if (!c) throw std::runtime_error("Control");
        SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(normal),TRUE);
        return c;
    }
    HFONT font(int size,int weight) const {
        return CreateFontW(-scale(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    }
    void init(HWND window) {
        hwnd=window;
        normal=font(16,FW_NORMAL);
        bold=font(22,FW_SEMIBOLD);
        headline=control(L"STATIC",L"Перетащите файлы или папку в это окно",22,16,530,36);
        SendMessageW(headline,WM_SETFONT,reinterpret_cast<WPARAM>(bold),TRUE);
        body=control(L"STATIC",L"Проверка открытия и эскизов выполняется на компьютере.\r\n"
                    L"TXT содержит типы, размеры изображений и коды проверки.\r\n"
                    L"Имена, пути, пиксели и метаданные в отчёт не записываются.",22,62,536,80);
        all=control(L"BUTTON",L"Проверить все кадры и страницы (дольше)",22,143,530,25,idAll);
        status=control(L"STATIC",L"Папки проверяются вместе с подпапками.",22,174,530,68);
        file=control(L"BUTTON",L"Выбрать файл",22,243,143,38,idFile);
        folder=control(L"BUTTON",L"Выбрать папку",174,243,152,38,idFolder);
        action=control(L"BUTTON",L"Сохранить TXT…",352,243,188,38,idAction);
        EnableWindow(action,FALSE);
        DragAcceptFiles(hwnd,TRUE);
    }
    void start(Paths inputs) {
        if (inputs.empty() || worker.joinable()) return;
        report={};
        progress.cancel=false;
        progress.processed=0;
        const auto scope=SendMessageW(all,BM_GETCHECK,0,0)==BST_CHECKED?Scope::all:Scope::first;
        worker=std::thread([this,scope,paths=std::move(inputs)] {
            try {report=scan(paths,progress,scope);}
            catch (...) {report={};}
            PostMessageW(hwnd,complete,0,0);
        });
        DragAcceptFiles(hwnd,FALSE);
        EnableWindow(all,FALSE);
        EnableWindow(file,FALSE);
        EnableWindow(folder,FALSE);
        EnableWindow(action,TRUE);
        SetWindowTextW(headline,L"Проверка изображений");
        SetWindowTextW(status,L"Чтение файлов…");
        SetWindowTextW(action,L"Остановить");
        SetTimer(hwnd,1,200,nullptr);
    }
    void write() {
        if (report.text.empty() || modal) return;
        modal=true;
        const auto path=choose(hwnd,idAction);
        if (!path.empty()) {
            if (save(path,report))
                SetWindowTextW(headline,L"Отчёт TXT сохранён");
            else MessageBoxW(hwnd,L"Не удалось создать новый TXT. Выберите свободное имя в доступной папке.",
                             title,MB_ICONWARNING);
        }
        modal=false;
    }
    void finish() {
        if (!worker.joinable()) return;
        worker.join();
        KillTimer(hwnd,1);
        if (closing) {DestroyWindow(hwnd);return;}
        EnableWindow(all,TRUE);
        EnableWindow(file,TRUE);
        EnableWindow(folder,TRUE);
        EnableWindow(action,!report.text.empty());
        SetWindowTextW(action,L"Сохранить TXT…");
        SetWindowTextW(headline,report.text.empty()?L"Ошибка проверки":
                       report.stopped?L"Проверка прервана или достигнут лимит":
                       report.files?L"Проверка завершена":L"Изображения не найдены");
        auto text=L"Проверено файлов "+std::to_wstring(report.files)+L"  •  Ошибок открытия "+
                  std::to_wstring(report.failed)+L"\r\nЧастично или превью "+std::to_wstring(report.recovered)+
                  L"  •  Без эскиза "+std::to_wstring(report.thumbnail_failures)+
                  L"\r\nПропущено или недоступно "+std::to_wstring(report.skipped);
        SetWindowTextW(status,text.c_str());
        if (report.files && !report.stopped) write();
        DragAcceptFiles(hwnd,TRUE);
    }
    void stop() {
        progress.cancel=true;
        EnableWindow(action,FALSE);
        SetWindowTextW(status,L"Остановка после текущего файла…");
    }
};

LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) try {
    auto self=reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if (msg==WM_CREATE) {
        self=static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        self->init(hwnd);
        return 0;
    }
    if (self) switch (msg) {
    case WM_DROPFILES: {
        HDROP drop=reinterpret_cast<HDROP>(wp);
        struct Guard {HDROP h;~Guard(){DragFinish(h);}} guard{drop};
        if (self->worker.joinable() || self->modal) return 0;
        Paths paths;
        const auto count=DragQueryFileW(drop,0xffffffff,nullptr,0);
        for (UINT i=0;i<count;++i) {
            auto n=DragQueryFileW(drop,i,nullptr,0);
            std::wstring name(n+1,0);
            if (n && DragQueryFileW(drop,i,name.data(),n+1)==n) paths.emplace_back(name.c_str());
        }
        self->start(std::move(paths));
        return 0;
    }
    case WM_COMMAND:
        if (self->modal) return 0;
        if (self->worker.joinable()) {
            if (LOWORD(wp)==idAction) self->stop();
        } else if (LOWORD(wp)==idAction) self->write();
        else if (LOWORD(wp)==idFile || LOWORD(wp)==idFolder) {
            self->modal=true;
            auto path=choose(hwnd,LOWORD(wp));
            self->modal=false;
            if (!path.empty()) self->start({path});
        }
        return 0;
    case WM_TIMER:
        if (self->worker.joinable() && !self->progress.cancel)
            SetWindowTextW(self->status,(L"Проверено файлов "+std::to_wstring(self->progress.processed.load())).c_str());
        return 0;
    case complete:self->finish();return 0;
    case WM_CLOSE:
        if (self->worker.joinable()) {self->closing=true;self->stop();}
        else DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
} catch (...) {
    MessageBoxW(hwnd,L"Не удалось выполнить операцию.",title,MB_ICONERROR);
    return msg==WM_CREATE?-1:0;
}

int run(HINSTANCE instance,int show) {
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if (!argv) return 2;
    Paths args;
#ifdef CPV_VIEWER_DIAGNOSTIC
    for (int i=2;i<argc;++i) args.emplace_back(argv[i]);
#else
    for (int i=1;i<argc;++i) args.emplace_back(argv[i]);
#endif
    LocalFree(argv);
    if (!args.empty() && (args.front()==L"--report"||args.front()==L"--report-all")) {
        if (args.size()<3) return 2;
        Progress p;
        auto report=scan(Paths(args.begin()+2,args.end()),p,args.front()==L"--report-all"?Scope::all:Scope::first);
        if (!save(args[1],report)) return 3;
        return !report.files || report.stopped || report.skipped ? 4 : 0;
    }
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 2;
    struct Com {~Com(){CoUninitialize();}} com;
    SetProcessDPIAware();
    Window ui;
    auto dc=GetDC(nullptr);
    if (dc) {ui.dpi=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(nullptr,dc);}
    WNDCLASSW c{};
    c.hInstance=instance;
    c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    c.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));
    c.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);
    c.lpszClassName=L"ClassicPhotoDiagnostic.Window";
    c.lpfnWndProc=proc;
    if (!RegisterClassW(&c)) return 2;
    constexpr DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT r{0,0,ui.scale(562),ui.scale(302)};
    AdjustWindowRect(&r,style,FALSE);
    if (!CreateWindowExW(0,c.lpszClassName,title,style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,
                         nullptr,nullptr,instance,&ui)) return 2;
    ShowWindow(ui.hwnd,show);
    UpdateWindow(ui.hwnd);
    if (!args.empty()) ui.start(std::move(args));
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0)
        if (!IsDialogMessageW(ui.hwnd,&msg)) {TranslateMessage(&msg);DispatchMessageW(&msg);}
    return 0;
}
} // namespace

#ifdef CPV_VIEWER_DIAGNOSTIC
int run_diagnostic(HINSTANCE instance,int show) try {
#else
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) try {
#endif
    return run(instance,show);
} catch (...) {
    return 2;
}
