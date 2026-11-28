@echo off
rem Build MSVC sans CMake. A lancer depuis "x64 Native Tools Command Prompt for VS".
setlocal
if not exist build mkdir build
rc /nologo /I src /fo build\app.res src\app.rc || goto :err
cl /nologo /std:c++17 /O1 /MT /utf-8 /W4 /DUNICODE /D_UNICODE /Fobuild\ ^
   src\main.cpp src\image.cpp build\app.res /Fe:CrosshairOverlay.exe ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:NO ^
   comctl32.lib comdlg32.lib shell32.lib ole32.lib windowscodecs.lib uuid.lib gdi32.lib user32.lib || goto :err
echo.
echo OK : CrosshairOverlay.exe
exit /b 0
:err
echo ECHEC du build.
exit /b 1
