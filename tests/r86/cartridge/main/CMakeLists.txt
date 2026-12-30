idf_component_register(SRCS "fixture.c" INCLUDE_DIRS "../../../../main"
    REQUIRES esp_timer esp_driver_uart esp_psram esp_partition tama_core)
