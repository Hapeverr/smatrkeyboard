idf_component_register(
    SRCS        "scheduler.c"
    INCLUDE_DIRS "include"
    REQUIRES    freertos log
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
