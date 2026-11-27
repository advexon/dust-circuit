@echo off
setlocal
call "%~1" >nul
if errorlevel 1 exit /b 1
pushd "%~2"
rc.exe /nologo /fo Launcher.res Launcher.rc
if errorlevel 1 exit /b 1
cl.exe /nologo /std:c++17 /O2 /MT /EHsc /DWIN32 "%~dp0Launcher.cpp" Launcher.res /Fe:DustCircuit.exe /link /SUBSYSTEM:WINDOWS user32.lib shell32.lib
set "launcherResult=%errorlevel%"
popd
exit /b %launcherResult%
