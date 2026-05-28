idf_component_register(
    SRCS        "main.c"
    INCLUDE_DIRS "."
    REQUIRES
        keyboard
        display
        pose
        hid
        buzzer
        wifi
        stats
        nvs_flash
        esp_netif
        esp_event
)
