@echo off
setlocal enabledelayedexpansion
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [ERROR] Could not initialize VS 2019 x64 Build Tools!
    exit /b 1
)

if not exist build mkdir build

echo [1/4] Assembling winmm proxy stubs (x64)...
ml64 /nologo /c /Fo build\winmm_stubs.obj src\mod\winmm_stubs.asm
if !errorlevel! neq 0 exit /b !errorlevel!

echo [2/4] Compiling winmm.dll (GTMF Live Trench Digging ^& Combat Engineering)...
cl /nologo /std:c++17 /O2 /MD /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /LD ^
   /Fo:build\ /Fe:build\winmm.dll ^
   src\common\log.cpp ^
   src\common\hook.cpp ^
   src\mod\winmm_proxy.cpp ^
   src\mod\trench_dig.cpp ^
   src\mod\trench_runtime.cpp ^
   src\mod\dllmain.cpp ^
   build\winmm_stubs.obj ^
   /link /DEF:src\mod\winmm.def user32.lib gdi32.lib d3d11.lib dxgi.lib d3dcompiler.lib
if !errorlevel! neq 0 exit /b !errorlevel!

echo [3/4] Compiling and running test_trench_dig.exe...
cl /nologo /std:c++17 /O2 /MT /utf-8 /EHsc /W3 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS ^
   /Fo:build\ /Fe:build\test_trench_dig.exe ^
   tests\test_trench_dig.cpp ^
   src\common\hook.cpp ^
   src\common\log.cpp
if !errorlevel! neq 0 exit /b !errorlevel!
build\test_trench_dig.exe
if !errorlevel! neq 0 exit /b !errorlevel!

echo [4/4] Packaging clean release zip...
if exist build\pkg rmdir /s /q build\pkg
mkdir build\pkg
copy /Y gtmf_mod.json build\pkg\gtmf_mod.json >nul
copy /Y build\winmm.dll build\pkg\winmm.dll >nul
copy /Y gtmf_trench.ini build\pkg\gtmf_trench.ini >nul
copy /Y README.md build\pkg\README.md >nul
copy /Y LICENSE build\pkg\LICENSE >nul
if exist build\gtmf-trench-dig-v0.4.0.zip del /Q build\gtmf-trench-dig-v0.4.0.zip
powershell -NoProfile -Command "Compress-Archive -Path 'build\pkg\*' -DestinationPath 'build\gtmf-trench-dig-v0.4.0.zip' -Force"
if !errorlevel! neq 0 exit /b !errorlevel!
rmdir /s /q build\pkg

if "%1"=="--install" (
    copy /Y build\winmm.dll ..\winmm.dll >nul
    if not exist ..\gtmf_trench.ini copy /Y gtmf_trench.ini ..\gtmf_trench.ini >nul
    echo [OK] Deployed winmm.dll + gtmf_trench.ini to game root!
) else (
    echo [OK] Built, tested, and packaged build\gtmf-trench-dig-v0.4.0.zip ^(no live install^)
)
