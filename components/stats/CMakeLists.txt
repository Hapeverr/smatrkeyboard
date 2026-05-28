idf_component_register(
    SRCS        "stats.c"
    INCLUDE_DIRS "."
    REQUIRES
        nvs_flash
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
