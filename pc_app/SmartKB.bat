@echo off
cd /d "D:\a_colleage\smatrkeyboard\pc_app"
start "" /B D:\anaconda3\pythonw.exe "D:\a_colleage\smatrkeyboard\pc_app\main.py"
echo SmartKB 已启动！右下角查看系统托盘图标
timeout /t 2 >nul
exit
