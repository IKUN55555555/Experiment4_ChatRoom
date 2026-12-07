@echo off
rem 实验四 多线程聊天室 - 一键编译脚本
rem 需要本机已安装 Qt 5.9.1 (MinGW 5.3 32bit)，路径不同请自行修改下面两行
set QTDIR=D:\Qt\5.9.1\mingw53_32
set MINGWDIR=D:\Qt\Tools\mingw530_32

set PATH=%QTDIR%\bin;%MINGWDIR%\bin;%PATH%
cd /d "%~dp0"

if not exist build mkdir build
cd build

"%QTDIR%\bin\qmake.exe" ..\ChatRoom.pro -spec win32-g++ "CONFIG+=release"
if errorlevel 1 goto fail

"%MINGWDIR%\bin\mingw32-make.exe" -j8
if errorlevel 1 goto fail

echo.
echo 编译完成：
echo   build\server\release\ChatServer.exe
echo   build\client\release\ChatClient.exe
goto end

:fail
echo.
echo 编译失败，请检查 Qt / MinGW 路径和上面的错误信息。

:end
pause
