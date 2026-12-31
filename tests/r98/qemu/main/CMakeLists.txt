idf_component_register(SRCS "fixture.c" "mix.c" "../../../../main/t18_nest_link.c"
    INCLUDE_DIRS "../../../../main"
    REQUIRES esp_timer esp_driver_uart esp_psram esp_partition t18_core tama_core)
target_compile_options(${COMPONENT_LIB} PRIVATE -Os)
