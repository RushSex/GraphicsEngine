@echo off
setlocal
set "GE_NO_CACHE="
cd /d "%~dp0"
set "GE_DX12_TEST=1"
start "" /wait ".\GraphicsEngine.exe"
set "result=%ERRORLEVEL%"
if "%result%"=="0" (
  echo DirectX 12 frame checks passed.
) else (
  echo DirectX 12 checks failed. See dx12.log and dx12-error.txt.
  if exist dx12-error.txt type dx12-error.txt
)
pause
exit /b %result%
