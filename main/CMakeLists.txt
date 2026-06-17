idf_component_register(
    SRCS        "main.c"
                "task_table.c"
                "app/keyboard_app.c"
                "app/display_app.c"
                "app/pose_app.c"
                "app/hid_app.c"
                "app/buzzer_app.c"
                "app/wifi_app.c"
                "app/stats_app.c"
                "app/rgb_app.c"
    INCLUDE_DIRS "."
                "app"
    REQUIRES
        scheduler
        i2c
        keyboard
        display
        pose
        hid
        buzzer
        wifi
        stats
        rgb
        nvs_flash
        esp_netif
        esp_event
)
