@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "result=0"
set "SDL_GPU_DRIVER=direct3d12"
echo [1/3] Direct3D 12
".\WrathOfEarthRE.exe" --diagnose-gpu --gpu
call :report %errorlevel%
set "SDL_GPU_DRIVER=vulkan"
echo [2/3] Vulkan
".\WrathOfEarthRE.exe" --diagnose-gpu --gpu
call :report %errorlevel%
set "SDL_GPU_DRIVER="
echo [3/3] Auto
".\WrathOfEarthRE.exe" --diagnose-gpu
call :report %errorlevel%
popd
echo Log: "%APPDATA%\WoE\WrathOfEarthRE\diagnostics.log"
if /i not "%~1"=="--no-pause" pause
exit /b %result%

:report
if "%1"=="0" (
    echo Vortex GPU OK
) else (
    echo Error %1 - ver / see diagnostics.log
    set "result=1"
)
exit /b
