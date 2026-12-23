@echo off
setlocal
set "GE_NO_CACHE="
cd /d "%~dp0"
set "GE_DX12_TEST="
set "GE_VALIDATE="
set "GE_BENCHMARK=1"
echo Timing DirectX 12 draws. Please wait...
start "" /wait ".\GraphicsEngine.exe"
set "result=%ERRORLEVEL%"
if "%result%"=="0" (
  type benchmark-gpu.txt
  echo Raw samples saved to benchmark-gpu.csv
) else (
  echo Benchmark failed. See dx12.log and benchmark-error.txt.
  if exist benchmark-error.txt type benchmark-error.txt
)
pause
exit /b %result%
