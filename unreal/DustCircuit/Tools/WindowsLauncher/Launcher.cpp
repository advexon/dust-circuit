#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>

namespace {
DWORD Run(const std::wstring& exe,const std::wstring& folder,const std::wstring& arguments) {
    std::wstring command=L"\""+exe+L"\" "+arguments;
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION child{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,folder.c_str(),&startup,&child)) {
        MessageBoxW(nullptr,L"The game files could not be opened. Extract the complete Windows ZIP to one folder.",L"Dust Circuit",MB_ICONERROR);
        return ERROR_FILE_NOT_FOUND;
    }
    CloseHandle(child.hThread);
    WaitForSingleObject(child.hProcess,INFINITE);
    DWORD result=EXIT_FAILURE;
    GetExitCodeProcess(child.hProcess,&result);
    CloseHandle(child.hProcess);
    return result;
}
bool HasExplicitRenderer() {
    int count=0;
    LPWSTR* args=CommandLineToArgvW(GetCommandLineW(),&count);
    if(!args)return false;
    bool specified=false;
    for(int i=1;i<count;i++) {
        for(const auto* option : {L"-dx11",L"-d3d11",L"-dx12",L"-d3d12",L"-vulkan",L"-nullrhi"}) {
            if(!_wcsicmp(args[i],option))specified=true;
        }
    }
    LocalFree(args);
    return specified;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR arguments,int) {
    std::vector<wchar_t> buffer(32768);
    const DWORD n=GetModuleFileNameW(nullptr,buffer.data(),static_cast<DWORD>(buffer.size()));
    if(!n || n==buffer.size())return ERROR_BAD_PATHNAME;
    const std::wstring path(buffer.data(),n);
    const auto folder=path.substr(0,path.find_last_of(L"\\/"));
    const auto engine=folder+L"\\DustCircuit-UE.exe";
    const std::wstring eventName=L"Local\\DustCircuitReady_"+std::to_wstring(GetCurrentProcessId())+L"_"+std::to_wstring(GetTickCount64());
    HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,eventName.c_str());
    if(ready)SetEnvironmentVariableW(L"DUST_CIRCUIT_READY_EVENT",eventName.c_str());
    DWORD code=Run(engine,folder,arguments);
    // Unreal returns 3 on a fatal startup error. Never restart a live or normally closed match.
    if(code==3 && ready && WaitForSingleObject(ready,0)==WAIT_TIMEOUT && !HasExplicitRenderer())
        code=Run(engine,folder,std::wstring(arguments)+L" -d3d11");
    if(ready)CloseHandle(ready);
    return static_cast<int>(code);
}
