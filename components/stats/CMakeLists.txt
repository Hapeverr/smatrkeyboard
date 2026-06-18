idf_component_register(
    SRCS        "stats_device.c"
    INCLUDE_DIRS "include"
    REQUIRES
        log
        nvs_flash
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
