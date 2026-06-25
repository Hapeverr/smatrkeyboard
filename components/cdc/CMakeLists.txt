idf_component_register(
    SRCS        "cdc_device.c"
    INCLUDE_DIRS "include"
    REQUIRES
        espressif__tinyusb
        esp_timer
        log
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
