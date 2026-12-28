idf_component_register(
    SRCS
        "tc_all.c"
        "tn4u/tn4u.c"
        "tn4u/tn4u_radio.c"
        "tn4u/tn4u_peer.c"
        "tn4u/tn4u_idle.c"
        "tn4u/tn4u_profile.c"
    INCLUDE_DIRS
        "."
    REQUIRES
        esp_system
)

target_compile_definitions(${COMPONENT_LIB} PUBLIC TC_HOST)
target_compile_definitions(${COMPONENT_LIB} PRIVATE RTC_MS)   # guest clock seconds from real milliseconds (periph_rtc_ms), not CPU cycles
target_compile_definitions(${COMPONENT_LIB} PUBLIC TC_IRLINK)   # (2026-12-20) infrared link between boards (main/irlink.c)
target_compile_options(${COMPONENT_LIB} PRIVATE -O3 -fjump-tables -ftree-switch-conversion -fno-crossjumping -fno-gcse -ffast-math -Wno-attributes -Wno-unused-function)
if(TAMANEST_DEV)   # (2026-12-06) developer builds: timing and busy-loop diagnostics in the core (main.c prints them)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TC_DIAG=1)
endif()
