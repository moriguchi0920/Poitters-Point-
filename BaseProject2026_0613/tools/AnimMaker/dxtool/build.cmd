@echo off
rem DxLib で .x を .mv1 に変換・確認するツールをビルドする(Visual Studio 2026)
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d %~dp0
set DXLIB=%~dp0..\..\..\dxlib
if not exist out mkdir out
cl /nologo /std:c++20 /EHsc /MT /utf-8 /wd4828 /I "%DXLIB%" main.cpp /Fe:dxtool.exe /link /LIBPATH:"%DXLIB%" /SUBSYSTEM:WINDOWS > build.log 2>&1
echo rc=%errorlevel%
