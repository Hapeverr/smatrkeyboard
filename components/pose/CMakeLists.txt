idf_component_register(
    SRCS        "pose_device.c"
    INCLUDE_DIRS "include"
    REQUIRES
        i2c
        driver
        esp_common
        log
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
