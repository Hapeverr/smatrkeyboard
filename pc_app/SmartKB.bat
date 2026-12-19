@echo off
setlocal
cd /d "%~dp0"
if exist "%~dp0dist\SmartKB.exe" (
    start "" "%~dp0dist\SmartKB.exe"
    exit /b
)
if exist "%~dp0.venv\Scripts\pythonw.exe" (
    start "" "%~dp0.venv\Scripts\pythonw.exe" "%~dp0main.py"
    exit /b
)
where pythonw.exe >nul 2>&1
if errorlevel 1 (
    echo Python was not found. See the Windows PC app setup in README.md.
    pause
    exit /b 1
)
start "" pythonw.exe "%~dp0main.py"
