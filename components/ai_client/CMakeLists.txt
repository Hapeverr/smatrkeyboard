idf_component_register(
    SRCS        "ai_client.c"
    INCLUDE_DIRS "include"
    REQUIRES
        esp_http_client
        esp-tls
        json
        nvs_flash
        wifi
        log
        esp_rom
        esp_common
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
