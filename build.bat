@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem Build x360-mocap with the installed Microsoft Xbox 360 XDK.
rem Usage: build.bat [path-to-XDK]
set "ROOT=%~dp0"
if not "%~1"=="" set "XEDK=%~1"
if not defined XEDK set "XEDK=C:\Program Files (x86)\Microsoft Xbox 360 SDK"
set "XBIN=%XEDK%\bin\win32"
set "OBJDIR=%ROOT%build\Release\obj"
set "BINDIR=%ROOT%build\Release\bin"

if not exist "%XBIN%\cl.exe" (
  echo [ERROR] XDK compiler not found: "%XBIN%\cl.exe"
  echo Set XEDK to the full Xbox 360 SDK path, or pass it as build.bat argument.
  exit /b 1
)
if not exist "%XBIN%\link.exe" (
  echo [ERROR] XDK linker not found: "%XBIN%\link.exe"
  exit /b 1
)
if not exist "%XBIN%\imagexex.exe" (
  echo [ERROR] imagexex.exe not found: "%XBIN%\imagexex.exe"
  exit /b 1
)

set "INCLUDE=%XEDK%\include\xbox;%XEDK%\TechPreview\Jul12Compiler\include\xbox;%ROOT%src"
set "LIB=%XEDK%\lib\xbox"
if not exist "%OBJDIR%" mkdir "%OBJDIR%"
if not exist "%BINDIR%" mkdir "%BINDIR%"

set "OBJS="
echo [1/3] Compiling Xbox 360 sources...
for %%f in ("%ROOT%src\*.cpp") do (
  echo   %%~nxf
  "%XBIN%\cl.exe" /nologo /c /MT /O2 /Oi /Ot /DNDEBUG /D_XBOX /W3 /Fo"%OBJDIR%\%%~nf.obj" "%%f"
  if errorlevel 1 goto :fail
  set "OBJS=!OBJS! "%OBJDIR%\%%~nf.obj""
)

echo [2/3] Linking Xenon executable...
set "RSP=%OBJDIR%\link.rsp"
>"%RSP%" echo /nologo /MACHINE:PPCBE /XEX:NO /STACK:262144,262144 /OUT:"%BINDIR%\default.exe"
>>"%RSP%" echo d3d9.lib d3dx9.lib xgraphics.lib nuiapi.lib nuihandles.lib st.lib xapilib.lib xnet.lib wsock32.lib xboxkrnl.lib
for %%f in ("%ROOT%src\*.cpp") do >>"%RSP%" echo "%OBJDIR%\%%~nf.obj"
"%XBIN%\link.exe" @"%RSP%"
if errorlevel 1 goto :fail

echo [3/3] Packaging default.xex...
"%XBIN%\imagexex.exe" /NOLOGO /IN:"%BINDIR%\default.exe" /OUT:"%BINDIR%\default.xex"
if errorlevel 1 goto :fail

echo.
echo [SUCCESS] "%BINDIR%\default.xex"
exit /b 0

:fail
echo.
echo [FAILED] Check the first compiler/linker error above.
exit /b 1
