set(dmc "${CMAKE_CURRENT_LIST_DIR}/../../../../components/dmc")
idf_component_register(SRCS "fixture.cpp" "${dmc}/gpce4.cpp" "${dmc}/st7735.cpp" "${dmc}/isa/unsp_amalgam.cpp"
    INCLUDE_DIRS "../../../../main" "${dmc}" "${dmc}/compat"
    REQUIRES esp_timer esp_driver_uart esp_psram esp_partition)
target_compile_options(${COMPONENT_LIB} PRIVATE -Os -fjump-tables -ftree-switch-conversion -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable -Wno-sign-compare -Wno-subobject-linkage)
set_source_files_properties("${dmc}/isa/unsp_amalgam.cpp" PROPERTIES COMPILE_OPTIONS "-O2")
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)
# Existing guest trace formats use unsigned for the S3's 32-bit unsigned long.
set_property(SOURCE "${dmc}/gpce4.cpp" "${dmc}/isa/unsp_amalgam.cpp"
             APPEND PROPERTY COMPILE_OPTIONS -Wno-error=format)
