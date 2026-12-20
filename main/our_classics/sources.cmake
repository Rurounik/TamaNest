set(TN_OUR_CLASSICS_ENABLED TRUE)
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_LIST_DIR}")
# TamaNest Classic R2e: independent V3/T7 interpreter sources
if(TN_OUR_CLASSICS_ENABLED)
    set(TN6502_DIR "${CMAKE_CURRENT_LIST_DIR}/classic_6502")
    set(TN6502_VENDOR
        "${TN6502_DIR}/vintage_v3cpu.c"
        "${TN6502_DIR}/vintage_uracpu.c"
        "${TN6502_DIR}/vintage_t7.c"
        "${TN6502_DIR}/vintage_t7_cpu.c"
        "${TN6502_DIR}/vintage_t7_memory.c"
        "${TN6502_DIR}/vintage_t7_eeprom.c"
        "${TN6502_DIR}/vintage_t7_sound.c"
        "${TN6502_DIR}/vintage_figure_data.c")
    target_sources(${COMPONENT_LIB} PRIVATE ${TN6502_VENDOR} "${TN6502_DIR}/vintage_tn_t7_port.c" "${TN6502_DIR}/vintage_mini191x.c" "${TN6502_DIR}/vintage_dpower_port.cpp")
    # Only vendored code: upstream style warnings must not break IDF -Werror.
    # No ARM JIT, no game-time patches, no forced RTC sync.
    set_source_files_properties(${TN6502_VENDOR} PROPERTIES COMPILE_OPTIONS "-Wno-error;-O2" COMPILE_DEFINITIONS "T7_FASTRUN;T7_VIDEO_CYCLES;T7_NO_SYNTH;T7_STOP;T7_STOP_KEYACT=4000000u;T7_PW_FIX;SPI_TRACE_MAX=1;T7_SND_RING=256u;T7_SND_SYN_N=4u;T7_HOT=")
endif()

# Pokémon Mini / PokeMini pinned source. Existing Classic flags unchanged.
set(TN_PMMINI_DIR "${CMAKE_CURRENT_LIST_DIR}/pokemini_cache")
set(TN_PMMINI_SOURCES
    "${TN_PMMINI_DIR}/freebios/freebios.c"
    "${TN_PMMINI_DIR}/source/CommandLine.c"
    "${TN_PMMINI_DIR}/source/Hardware.c"
    "${TN_PMMINI_DIR}/source/Joystick.c"
    "${CMAKE_CURRENT_LIST_DIR}/pokemini_generated/MinxAudio_enhanced08.c"
    "${TN_PMMINI_DIR}/source/MinxColorPRC.c"
    "${TN_PMMINI_DIR}/source/MinxCPU_CE.c"
    "${TN_PMMINI_DIR}/source/MinxCPU_CF.c"
    "${TN_PMMINI_DIR}/source/MinxCPU_SP.c"
    "${TN_PMMINI_DIR}/source/MinxCPU_XX.c"
    "${TN_PMMINI_DIR}/source/MinxCPU.c"
    "${TN_PMMINI_DIR}/source/MinxIO.c"
    "${TN_PMMINI_DIR}/source/MinxIRQ.c"
    "${TN_PMMINI_DIR}/source/MinxLCD.c"
    "${TN_PMMINI_DIR}/source/MinxPRC.c"
    "${TN_PMMINI_DIR}/source/MinxTimers.c"
    "${TN_PMMINI_DIR}/source/Multicart.c"
    "${TN_PMMINI_DIR}/source/PMCommon.c"
    "${CMAKE_CURRENT_LIST_DIR}/pokemini_generated/PokeMini_psram07.c"
    "${TN_PMMINI_DIR}/source/Video_x1.c"
    "${TN_PMMINI_DIR}/source/Video_x2.c"
    "${TN_PMMINI_DIR}/source/Video_x3.c"
    "${TN_PMMINI_DIR}/source/Video_x4.c"
    "${TN_PMMINI_DIR}/source/Video_x5.c"
    "${TN_PMMINI_DIR}/source/Video_x6.c"
    "${TN_PMMINI_DIR}/source/Video_x7.c"
    "${TN_PMMINI_DIR}/source/Video.c"
    "${TN_PMMINI_DIR}/resource/PokeMini_ColorPal.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/compat/compat_posix_string.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/compat/compat_snprintf.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/compat/compat_strcasestr.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/compat/compat_strl.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/compat/fopen_utf8.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/encodings/encoding_utf.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/file/file_path.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/file/file_path_io.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/streams/file_stream.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/streams/file_stream_transforms.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/streams/memory_stream.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/string/stdstring.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/time/rtime.c"
    "${TN_PMMINI_DIR}/libretro/libretro-common/vfs/vfs_implementation.c"
)
target_sources(${COMPONENT_LIB} PRIVATE ${TN_PMMINI_SOURCES} "${CMAKE_CURRENT_LIST_DIR}/pmmini_core.c")
target_include_directories(${COMPONENT_LIB} PRIVATE
    "${TN_PMMINI_DIR}/source"
    "${TN_PMMINI_DIR}/resource"
    "${TN_PMMINI_DIR}/freebios"
    "${TN_PMMINI_DIR}/libretro"
    "${TN_PMMINI_DIR}/libretro/libretro-common/include"
)
set_source_files_properties(${TN_PMMINI_SOURCES} "${CMAKE_CURRENT_LIST_DIR}/pmmini_core.c" PROPERTIES COMPILE_DEFINITIONS "__LIBRETRO__;MINX_AUDIOFREQ=44100;MINX_AUDIOINC=184969")
# Do not apply legacy third-party warning exceptions to our wrapper or other cores.
set_source_files_properties(${TN_PMMINI_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wno-error")

# Devilgotchi R38 independent TNX v3 runtime (independent R45 Classics).
if(TN_OUR_CLASSICS_ENABLED)
    target_sources(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/devil/devil_bridge.cpp")
endif()
