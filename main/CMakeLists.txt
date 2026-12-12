idf_component_register(
    SRCS "main.c" "motor.c" "control.c" "wifi_ap.c" "web_server.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES driver esp_http_server esp_wifi esp_netif nvs_flash spiffs
)

# Builds the web page into a SPIFFS image; `idf.py flash` writes it as well.
spiffs_create_partition_image(storage ../data FLASH_IN_PROJECT)
