idf_component_register(SRCS "pair.c"
    INCLUDE_DIRS "../../../../main" "../../../../components/dmc" "../../../../components/tama_core"
    REQUIRES esp_eth esp_event esp_netif esp_timer esp_driver_uart esp_psram
             esp_http_client esp-tls tcp_transport mbedtls)
target_compile_definitions(${COMPONENT_LIB} PRIVATE TC_HOST TC_IRLINK RTC_MS)
if(TN_QEMU_LCD)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE CONFIG_TAMANEST_BOARD_LCD154=1)
endif()
