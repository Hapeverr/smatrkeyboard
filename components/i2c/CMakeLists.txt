idf_component_register(
    SRCS        "i2c_bus.c"
    INCLUDE_DIRS "include"
    REQUIRES
        driver
        esp_common
        log
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
