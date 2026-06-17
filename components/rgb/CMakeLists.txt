idf_component_register(
    SRCS        "rgb_device.c"
    INCLUDE_DIRS "include"
    REQUIRES
        espressif__led_strip
        esp_common
        log
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
