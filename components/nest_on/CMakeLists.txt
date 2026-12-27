idf_component_register(SRCS "arm.c" "machine.c" "canvas.c" "radio.c" INCLUDE_DIRS ".")
target_compile_options(${COMPONENT_LIB} PRIVATE -O3 -fjump-tables -ftree-switch-conversion -fno-strict-aliasing -Wno-misleading-indentation)
