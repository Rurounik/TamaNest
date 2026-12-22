# Standalone C machine. pix_cpu.c includes the paged ARM implementation.
idf_component_register(
    SRCS "pix_cart.c" "core/pix_machine.c" "core/pix_cpu.c" "core/pix_hw.c"
         "core/pix_ppu.c" "core/pix_audio.c" "core/pix_state.c"
    INCLUDE_DIRS "." "core"
    PRIV_REQUIRES heap)
target_compile_definitions(${COMPONENT_LIB} PRIVATE PIX_STATE_PTR=1 PIX_PAL_PTR=1)
target_compile_options(${COMPONENT_LIB} PRIVATE -Os -fjump-tables -ftree-switch-conversion
    -fno-strict-aliasing -fwrapv -Wno-unused-function -Wno-unused-variable
    -Wno-sign-compare -Wno-misleading-indentation -Wno-unused-but-set-variable)
