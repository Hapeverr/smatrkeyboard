@echo off
echo ========================================
echo   SmartKB PC App — PyInstaller 打包
echo ========================================
echo.

REM Install dependencies
pip install -r requirements.txt

REM Clean old build
rmdir /s /q build dist 2>nul

REM Build single exe
pyinstaller --onefile --windowed ^
    --name "SmartKB" ^
    --add-data "static;static" ^
    --hidden-import pystray._win32 ^
    --hidden-import serial.tools.list_ports_windows ^
    main.py

echo.
echo ========================================
echo   打包完成！exe 在 dist\SmartKB.exe
echo ========================================
pause
