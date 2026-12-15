@echo off
setlocal
call "%STACK_VARS%" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0..\build"
cl /nologo /std:c++17 /utf-8 /LD /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE /MP4 ..\src\%1.cpp /link user32.lib gdi32.lib comctl32.lib advapi32.lib wtsapi32.lib /OUT:%1.dll
exit /b %ERRORLEVEL%
