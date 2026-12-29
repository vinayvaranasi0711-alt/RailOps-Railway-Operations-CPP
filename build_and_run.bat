@echo off
setlocal
cd /d "%~dp0"
echo [1/2] Building RailOps...
g++ -std=c++17 -O2 -Wall -Wextra app.cpp -mwindows -municode -lcomctl32 -luser32 -lgdi32 -lshell32 -o RailOpsApp.exe
if errorlevel 1 (
  echo.
  echo Build failed. Read the compiler errors above.
  pause
  exit /b 1
)
echo.
echo [2/2] Launching RailOps...
start "" "%~dp0RailOpsApp.exe"
endlocal
