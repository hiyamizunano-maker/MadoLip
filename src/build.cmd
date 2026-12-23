@echo off
setlocal
cd /d "%~dp0"
set "V=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207"
set "K=%~dp0..\..\work\c"
set "I=%K%\Include\10.0.22621.0"
set "S=%~dp0..\..\work\Spout-SDK-binaries\Libs_2-007-018"
set "PATH=%V%\bin\Hostx64\x64;%PATH%"
set "INCLUDE=%V%\include;%I%\shared;%I%\um;%I%\ucrt;%I%\winrt;%S%\include\SpoutDX;%S%\include\SpoutGL"
set "LIB=%V%\lib\x64;%K%\um\x64;%K%\ucrt\x64;%S%\MT\lib"
set "TEMP=%~dp0..\..\work"
set "TMP=%TEMP%"
cl /nologo /std:c++17 /MT /O1 /EHsc /utf-8 /DNDEBUG /DSPOUT_STATIC /Fo"%TEMP%\app.obj" /Fe:..\MadoLip.exe app.cpp /link /MANIFEST:NO /IMPLIB:"%TEMP%\MadoLip.lib" /subsystem:windows SpoutDX_static.lib Spout_static.lib user32.lib gdi32.lib comdlg32.lib comctl32.lib winmm.lib d3d11.lib d3dcompiler.lib dxgi.lib windowscodecs.lib ole32.lib advapi32.lib shell32.lib shlwapi.lib opengl32.lib version.lib psapi.lib


if errorlevel 1 exit /b 1
"%K%\bin\10.0.22621.0\x64\mt.exe" -nologo -manifest app.manifest "-outputresource:..\MadoLip.exe;#1"

