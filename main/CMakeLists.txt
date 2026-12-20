idf_component_register(
    SRCS "main.c" "rtc_pcf85063.c" "battery_axp2101.c" "wifi_update.c" "file_server.c" "font_p2_woff2.c" "dlc.c" "t18_bench.c" "t18_game.c" "t18_ble.c" "t18_nest_link.c" "nest_bt_budget.c" "tn4u_ble.c" "battery_lcd154.c" "skin_img.c" "jpg_thumb.c" "motion.c"
    INCLUDE_DIRS "."
    LDFRAGMENTS "our_classics/vintage.lf"
    REQUIRES tama_core t18_core fatfs esp_timer esp_partition nvs_flash esp_driver_gpio perfmon esp_pm esp_driver_usb_serial_jtag app_update esp_wifi esp_netif esp_event esp_http_client mbedtls esp_http_server dns_server bt esp_adc
)

# Developer build (battery diary, flash-save records, traces) without editing main.c: idf.py -DTAMANEST_DEV=1 ...
if(TAMANEST_DEV)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TL_DEVLOG=1)
endif()
if(TAMANEST_MPTEST)   # 2026-12-05: one-time memory protection test at start-up (must end in a protection fault)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TL_MPTEST=1)
endif()
if(TAMANEST_SNAP)   # quick menu SNAPSHOT items (RAM + screen to SD:/snaps, for finding pet data addresses)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TL_RAMDUMP=3)
endif()

# 2026-12-03: the firmware is built for size (room for Bluetooth); main keeps -O2 (screen conversion, sound, emulator glue)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)
# R06: the ESP-IDF NimBLE port calls the public controller initializer.
# The wrapper changes its local config only during the native peer init;
# leave the global sdkconfig and the 4U/MyMeets peripheral budget unchanged.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_bt_controller_init")
idf_component_get_property(LVGL_LIB lvgl__lvgl COMPONENT_LIB)
target_compile_options(
    ${LVGL_LIB}
    PRIVATE
        -DLV_LVGL_H_INCLUDE_SIMPLE
        -Wno-attributes
)
if(TAMANEST_AUTOTEST)   # 2026-12-03: starts roms/on_magic_en.bin by itself, presses C every 1.5 s (with and without screen updates), no save
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TL_AUTOTEST=${TAMANEST_AUTOTEST})
endif()
if(TAMANEST_MENUSHOT)   # 2026-12-07: README screenshots - a menu shown unchanged for 3 s is printed over USB (MSHOT lines)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TL_MENUSHOT=1)
endif()
if(TAMANEST_T18BENCH)   # T18 (Meets/On) speed test at start-up, ROM in SD:/t18/
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TL_T18BENCH=1)
endif()
# Sole Classics provider. This port targets AMOLED 2.16, not LCD154.
if(CONFIG_TAMANEST_BOARD_LCD154)
    message(FATAL_ERROR "AMOLED R45 Classics target only: select AMOLED 2.16")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/our_classics/sources.cmake")
target_compile_definitions(${COMPONENT_LIB} PRIVATE TN_OUR_CLASSICS=1)
set_source_files_properties(main.c PROPERTIES COMPILE_OPTIONS "-Wno-unused-function;-Wno-unused-variable")
