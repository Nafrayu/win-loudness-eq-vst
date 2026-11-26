@echo off
setlocal

rem Build the plugin, then build and run the smoke test.

set "ROOT=%~dp0"
if not defined VSTSDK_DIR set "VSTSDK_DIR=%ROOT%..\vstsdk2.4"

call "%ROOT%build.bat"
if errorlevel 1 exit /b 1

call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1

if not exist "%ROOT%build" mkdir "%ROOT%build"
pushd "%ROOT%build"

cl /nologo /O2 /EHsc /I"%VSTSDK_DIR%" /I"%ROOT%src" ^
	"%ROOT%tests\test_plugin.cpp" "%ROOT%src\leq.c" ^
	/Fe:"test_plugin.exe"

set "ERR=%errorlevel%"
if not "%ERR%"=="0" (
	popd
	exit /b %ERR%
)

test_plugin.exe win-loudness-eq.dll
set "ERR=%errorlevel%"
popd
exit /b %ERR%
