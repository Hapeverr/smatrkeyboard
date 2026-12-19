@echo off
setlocal
cd /d "%~dp0"

echo ========================================
echo   SmartKB PC App - PyInstaller build
echo ========================================
echo.

set "PYTHON_EXE=python"
if exist "%~dp0.venv\Scripts\python.exe" set "PYTHON_EXE=%~dp0.venv\Scripts\python.exe"

"%PYTHON_EXE%" -m pip install -r requirements.txt
if errorlevel 1 goto failed

"%PYTHON_EXE%" -m PyInstaller --clean --onefile --windowed ^
    --name "SmartKB" ^
    --icon "static\webui-icon.ico" ^
    --add-data "static;static" ^
    --hidden-import pystray._win32 ^
    --hidden-import serial.tools.list_ports_windows ^
    --exclude-module IPython ^
    --exclude-module matplotlib ^
    --exclude-module numpy ^
    --exclude-module pandas ^
    --exclude-module scipy ^
    --exclude-module pytest ^
    --exclude-module sphinx ^
    --exclude-module docutils ^
    --exclude-module PyQt5 ^
    --exclude-module qtpy ^
    --exclude-module tkinter ^
    --exclude-module _tkinter ^
    --exclude-module jedi ^
    --exclude-module parso ^
    --exclude-module black ^
    --exclude-module yapf ^
    --exclude-module lxml ^
    --exclude-module notebook ^
    --exclude-module jupyter ^
    --exclude-module nbformat ^
    --exclude-module zmq ^
    main.py
if errorlevel 1 goto failed

echo.
echo ========================================
echo   Build complete: dist\SmartKB.exe
echo ========================================
exit /b 0

:failed
echo.
echo ========================================
echo   Build failed
echo ========================================

exit /b 1
