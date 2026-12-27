idf_component_register(SRCS "dmc.cpp" "nano.cpp" "digivice.cpp" "gpce4.cpp" "st7735.cpp" "isa/unsp_amalgam.cpp" INCLUDE_DIRS "." PRIV_INCLUDE_DIRS "compat" PRIV_REQUIRES esp_timer)
target_compile_options(${COMPONENT_LIB} PRIVATE -Os -fjump-tables -ftree-switch-conversion -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable -Wno-sign-compare)
set_source_files_properties(isa/unsp_amalgam.cpp digivice.cpp nano.cpp PROPERTIES COMPILE_OPTIONS "-O2")
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)
