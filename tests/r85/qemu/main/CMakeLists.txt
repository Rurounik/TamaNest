idf_component_register(SRCS "pair.c"
    INCLUDE_DIRS "../../../../main" "../../../../components/dmc"
    REQUIRES esp_eth esp_event esp_netif esp_timer esp_driver_uart esp_psram
             esp_http_client esp-tls tcp_transport mbedtls)
