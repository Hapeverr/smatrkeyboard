idf_component_register(
    SRCS        "buzzer.c"
    INCLUDE_DIRS "."
    REQUIRES
        driver
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
