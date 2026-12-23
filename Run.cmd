@echo off
setlocal
set "GE_DX12_TEST="
set "GE_BENCHMARK="
cd /d "%~dp0"
cmake -S . -B build-windows -A x64 -DBUILD_TESTING=ON || goto fail
cmake --build build-windows --config Release || goto fail
if exist build-windows\dx12-error.txt del build-windows\dx12-error.txt
ctest --test-dir build-windows -C Release --output-on-failure || goto fail
copy /Y build-windows\Release\dx12.log build-windows\validation.log >nul
start "" "build-windows\Release\GraphicsEngine.exe"
exit /b 0
:fail
if exist build-windows\Release\dx12.log type build-windows\Release\dx12.log
if exist build-windows\dx12-error.txt type build-windows\dx12-error.txt
echo Build or test failed. Check the first error above.
pause
exit /b 1
