@echo off
setlocal
set "ROOT=%~dp0.."
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" > nul
if errorlevel 1 (
    echo Failed to initialize Visual Studio 2022 x64 Build Tools!
    exit /b 1
)

cd /d "%~dp0"
if not exist "%ROOT%\build\c_obj" mkdir "%ROOT%\build\c_obj"
if exist "%ROOT%\dist\Saisei" rmdir /s /q "%ROOT%\dist\Saisei"
mkdir "%ROOT%\dist\Saisei"

echo [1/5] Compiling Saisei.exe (Pure C11 + Win32 + GDI+ + DWM + libVLC)...
rc /nologo /fo "%ROOT%\build\c_obj\saisei.res" saisei.rc || exit /b 1
cl /nologo /TC /std:c11 /utf-8 /O2 /W4 /WX /DUNICODE /D_UNICODE ^
   /Fo"%ROOT%\build\c_obj\\" /Fe"%ROOT%\dist\Saisei\Saisei.exe" ^
   main.c common.c win11_dwm.c vlc_loader.c playlist.c settings.c file_assoc.c ui_icons.c ui_overlays.c ui_dialogs.c ^
   /link /SUBSYSTEM:WINDOWS "%ROOT%\build\c_obj\saisei.res" ^
   user32.lib gdi32.lib gdiplus.lib dwmapi.lib comdlg32.lib shell32.lib ole32.lib shlwapi.lib advapi32.lib || exit /b 1

echo [2/5] Compiling UninstallSaisei.exe (Pure C11)...
rc /nologo /fo "%ROOT%\build\c_obj\uninst.res" uninst.rc || exit /b 1
cl /nologo /TC /std:c11 /utf-8 /O2 /W4 /WX /DUNICODE /D_UNICODE ^
   /Fo"%ROOT%\build\c_obj\\" /Fe"%ROOT%\dist\Saisei\UninstallSaisei.exe" ^
   installer_uninst.c common.c file_assoc.c ^
   /link /SUBSYSTEM:WINDOWS "%ROOT%\build\c_obj\uninst.res" ^
   user32.lib shell32.lib ole32.lib advapi32.lib || exit /b 1

echo [3/5] Copying bundled libVLC 3.0.24 codecs...
robocopy "%ROOT%\libvlc" "%ROOT%\dist\Saisei\libvlc" /E /NFL /NDL /NJH /NJS /NC /NS > nul
if errorlevel 8 exit /b 1

echo [4/5] Packing payload archive (saisei_c_payload.zip)...
if exist "%ROOT%\build\saisei_c_payload.zip" del /f /q "%ROOT%\build\saisei_c_payload.zip"
tar.exe -a -cf "%ROOT%\build\saisei_c_payload.zip" -C "%ROOT%\dist\Saisei" . || exit /b 1

echo [5/5] Compiling SaiseiSetup.exe (Pure C11 Elevated Installer)...
rc /nologo /fo "%ROOT%\build\c_obj\setup.res" setup.rc || exit /b 1
cl /nologo /TC /std:c11 /utf-8 /O2 /W4 /WX /DUNICODE /D_UNICODE ^
   /Fo"%ROOT%\build\c_obj\\" /Fe"%ROOT%\dist\SaiseiSetup.exe" ^
   installer_setup.c common.c win11_dwm.c file_assoc.c ^
   /link /SUBSYSTEM:WINDOWS "%ROOT%\build\c_obj\setup.res" ^
   user32.lib gdi32.lib gdiplus.lib dwmapi.lib comctl32.lib shell32.lib ole32.lib advapi32.lib || exit /b 1

echo.
echo === BUILD COMPLETE ===
dir "%ROOT%\dist\Saisei\Saisei.exe" "%ROOT%\dist\Saisei\UninstallSaisei.exe" "%ROOT%\dist\SaiseiSetup.exe"
