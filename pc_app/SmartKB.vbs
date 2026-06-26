' SmartKB PC App — 一键启动（静默双擎）
' 双击 → 右下角蓝色键盘图标 → 右键打开设置
Set WshShell = CreateObject("WScript.Shell")
WshShell.CurrentDirectory = "D:\a_colleage\smatrkeyboard\pc_app"
WshShell.Run "D:\anaconda3\pythonw.exe ""D:\a_colleage\smatrkeyboard\pc_app\main.py""", 0, False
