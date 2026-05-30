idf_component_register(
    SRCS        "keyboard_device.c"
    INCLUDE_DIRS "include"
    REQUIRES
        driver
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
