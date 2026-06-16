idf_component_register(
    SRCS        "display_device.c"
                "display_font.c"
    INCLUDE_DIRS "include"
    REQUIRES
        i2c
        driver
        esp_lcd
        waveshare__esp_oled_ssd1309
        esp_common
        log
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
