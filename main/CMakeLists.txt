idf_component_register(
    SRCS
        "main.c"
        "rfid/rfid_manager.c"
        "wifi/wifi_manager.c"
        "smartstock/smartstock_manager.c"

    INCLUDE_DIRS
        "."
        "rfid"
        "wifi"
        "smartstock"

    REQUIRES
        esp_wifi
        esp_event
        esp_netif
        nvs_flash
        esp_http_client
        esp_http_server
        esp_websocket_client
        json
)
