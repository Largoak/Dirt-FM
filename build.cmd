@echo off
setlocal
cd /d "%~dp0"
if not defined PYTHON set "PYTHON=python"
if not exist build\obj mkdir build\obj
"%PYTHON%" tools\deps.py || exit /b 1
if not defined VSCMD_VER (
 for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if not defined VSCMD_VER exit /b 2
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 2
set "CC=cl /nologo /std:c++20 /O2 /DNDEBUG /DNOMINMAX /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /MT /EHa /utf-8 /Ibuild\loader\sdk /Ibuild\audio /Isrc /Fobuild\obj\"
set "CORE=build\obj\audio.obj build\obj\config.obj build\obj\network.obj winhttp.lib ole32.lib user32.lib"
%CC% /W2 /MP /c src\audio.cpp src\config.cpp src\network.cpp || exit /b 1
%CC% /W4 tests\streams.cpp %CORE% /Fe:build\stream_test.exe || exit /b 1
if /i "%1"=="streams" goto streams
%CC% /W4 /LD src\main.cpp src\worker.cpp %CORE% /Fe:build\cab_radio.dll /link /IMPLIB:build\obj\cab_radio.lib || exit /b 1
dumpbin /nologo /imports build\cab_radio.dll > build\imports.txt || exit /b 1
dumpbin /nologo /exports build\cab_radio.dll > build\exports.txt || exit /b 1
%CC% /W4 tests\offline.cpp src\worker.cpp %CORE% /Fe:build\offline.exe || exit /b 1
%CC% /W4 tests\recovery.cpp build\obj\worker.obj build\obj\config.obj winhttp.lib /Fe:build\recovery.exe || exit /b 1
%CC% /W4 /LD tests\sdk_stub.cpp /Fe:build\test_loader_stub.dll /link /IMPLIB:build\obj\stub.lib || exit /b 1
%CC% /W4 tests\host.cpp /Fe:build\host.exe || exit /b 1
set "L=build\loader\src"
%CC% /I%L% /W2 /MP tests\loader.cpp %L%\mod_config.cpp %L%\manifest.cpp %L%\mod_dirs.cpp %L%\official.cpp /Fe:build\loader_test.exe /link user32.lib bcrypt.lib || exit /b 1
"%PYTHON%" tools\package.py || exit /b 1
if /i "%1"=="build" exit /b 0
"%PYTHON%" tests\test.py || exit /b 1
:streams
build\stream_test.exe mod\stations.toml
exit /b %errorlevel%
