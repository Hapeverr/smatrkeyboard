# astra OLED UI 框架（C++，移植自 Pagrent/oled-ui-astra-idfcomponent）
# 源文件保持上游 src/astra/ 布局，使文件内 "../../include/astra/*.h" 相对路径自洽。
# 排除 ESP32S3_HAL.cpp —— 那是上游的 SPI + 独立按键硬件实现。
# SmartKB 用 I2C + 竖屏 + 矩阵键盘，阶段1 会写自己的 SmartKbHAL 子类替换。
idf_component_register(
    SRCS
        "src/astra/astra_app.cpp"
        "src/astra/astra_logo.cpp"
        "src/astra/astra_rocket.cpp"
        "src/astra/camera.cpp"
        "src/astra/hal.cpp"
        "src/astra/launcher.cpp"
        "src/astra/menu.cpp"
        "src/astra/plugin.cpp"
        "src/astra/selector.cpp"
        "src/astra/widget.cpp"
    INCLUDE_DIRS
        "include"
        "src/astra"
    REQUIRES
        u8g2
        freertos
        driver
        esp_timer
)
