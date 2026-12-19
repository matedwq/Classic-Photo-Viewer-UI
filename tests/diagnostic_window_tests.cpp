// Exercise the actual windowed executable with Explorer's drop-on-EXE
// argument convention. Dismiss its Save As dialog without saving anything.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <iostream>
#include <string>
#include <string_view>

namespace {
struct Windows {
    DWORD pid;
    HWND main{},save{};
};
BOOL CALLBACK find(HWND hwnd,LPARAM data) {
    auto& w=*reinterpret_cast<Windows*>(data);
    DWORD pid=0;
    GetWindowThreadProcessId(hwnd,&pid);
    if (pid!=w.pid || !IsWindowVisible(hwnd)) return TRUE;
    wchar_t name[100]{};
    GetClassNameW(hwnd,name,100);
    if (std::wstring_view(name)==L"ClassicPhotoDiagnostic.Window") w.main=hwnd;
    if (std::wstring_view(name)==L"#32770") w.save=hwnd;
    return TRUE;
}
bool verify(const wchar_t* program,const wchar_t* path) {
    std::wstring command=L"\""+std::wstring(program)+L"\" \""+path+L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(program,command.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))
        return false;
    CloseHandle(pi.hThread);
    bool sawSave=false,closed=false;
    const auto start=GetTickCount64();
    while (GetTickCount64()-start<30000 && WaitForSingleObject(pi.hProcess,100)==WAIT_TIMEOUT) {
        Windows w{pi.dwProcessId};
        EnumWindows(find,reinterpret_cast<LPARAM>(&w));
        if (!w.main) continue;
        if (w.save) {
            wchar_t caption[128]{};
            GetWindowTextW(w.save,caption,128);
            if (std::wstring_view(caption).find(L"TXT")==std::wstring_view::npos) continue;
            sawSave=true;
            PostMessageW(w.save,WM_CLOSE,0,0);
        } else if (sawSave && IsWindowEnabled(w.main)) {
            PostMessageW(w.main,WM_CLOSE,0,0);
            closed=true;
            break;
        }
    }
    DWORD code=1;
    if (WaitForSingleObject(pi.hProcess,5000)==WAIT_OBJECT_0)
        GetExitCodeProcess(pi.hProcess,&code);
    else TerminateProcess(pi.hProcess,1);
    CloseHandle(pi.hProcess);
    return closed && code==0;
}
}
int wmain(int argc,wchar_t** argv) {
    if (argc!=4) return 2;
    if (!verify(argv[1],argv[2]) || !verify(argv[1],argv[3])) return 1;
    std::cout<<"File and folder drop arguments, save dialog and cancel PASS\n";
}
