@echo off
setlocal

rem Build the 64-bit VST2 plugin with the MSVC toolchain.
rem Override VSTSDK_DIR if the SDK lives somewhere else.

set "ROOT=%~dp0"
if not defined VSTSDK_DIR set "VSTSDK_DIR=%ROOT%..\vstsdk2.4"
set "SDKSRC=%VSTSDK_DIR%\public.sdk\source\vst2.x"

if not exist "%VSTSDK_DIR%\pluginterfaces\vst2.x\aeffect.h" (
	echo VST2 SDK not found at "%VSTSDK_DIR%".
	exit /b 1
)

call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 (
	echo Could not initialise the Visual Studio environment.
	exit /b 1
)

if not exist "%ROOT%build" mkdir "%ROOT%build"
pushd "%ROOT%build"

cl /nologo /LD /O2 /fp:precise /EHsc /D_CRT_SECURE_NO_WARNINGS /DWIN32 ^
	/I"%VSTSDK_DIR%" /I"%SDKSRC%" /I"%ROOT%src" ^
	"%ROOT%src\loudness_eq.cpp" "%ROOT%src\leq.c" ^
	"%SDKSRC%\audioeffect.cpp" "%SDKSRC%\audioeffectx.cpp" "%SDKSRC%\vstplugmain.cpp" ^
	/Fe:"win-loudness-eq.dll" ^
	/link /DEF:"%ROOT%src\loudness_eq.def"

set "ERR=%errorlevel%"
popd
if not "%ERR%"=="0" exit /b %ERR%

echo.
echo Built %ROOT%build\win-loudness-eq.dll
