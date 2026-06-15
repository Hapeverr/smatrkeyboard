idf_component_register(
    SRCS        "hid_device.c"
                "usb_descriptors.c"
    INCLUDE_DIRS "include"
    REQUIRES
        espressif__tinyusb
        log
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
