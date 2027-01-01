@echo off
rem Builds BattSkyra.exe with MinGW-w64 (g++ and windres on PATH).
setlocal
cd /d "%~dp0"
where g++ >nul 2>nul || (echo ERROR: MinGW-w64 g++ was not found. Open the MSYS2 MINGW64 terminal and run this file there.& exit /b 1)
where windres >nul 2>nul || (echo ERROR: windres was not found. Install the MinGW-w64 toolchain in MSYS2.& exit /b 1)
if not exist build mkdir build
windres -i res\app.rc -o build\app_res.o || exit /b 1
(for %%f in (src\drivers\*.cpp) do @echo "%%f") > build\drivers.rsp
g++ -std=c++17 -Os -municode -mwindows -static -s -ffunction-sections -fdata-sections -Wl,--gc-sections ^
    -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -Wall -Wno-missing-field-initializers ^
    src\main.cpp src\updater.cpp src\update_download.cpp src\i18n.cpp src\app_settings.cpp src\environment.cpp src\settings_ui.cpp src\color_picker.cpp src\location_service.cpp src\lockscreen.cpp src\devices.cpp src\widget.cpp src\hid.cpp @build\drivers.rsp ^
    build\app_res.o -o "BattSkyra.exe" ^
    -lws2_32 -lbcrypt -lversion -lbluetoothapis -lhid -lsetupapi -lcfgmgr32 -lole32 -loleaut32 -lcomctl32 -lgdi32 -lruntimeobject -lwinhttp -lcrypt32 -luuid -lshell32 -lshcore -lshlwapi -lgdiplus -lcomdlg32 -ldwmapi || exit /b 1
echo Built BattSkyra.exe
