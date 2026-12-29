#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "dmc.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Digivice Digivice;
enum { DV_SIDE=128, DV_BYTES=0x2000000, DV_FIFO=25 };
typedef enum { DV_UNKNOWN, DV_D3, DV_ARK, DV_25 } DvModel;
enum { DV_OK=1, DV_BACK=2, DV_POWER=4, DV_PREV=8, DV_NEXT=16, DV_SLASH=32 };
enum { DV_MORE, DV_WAIT, DV_FRAME, DV_OFF, DV_ERROR };
#define DV_HEADER 0x532d5047u
#define DV_SAVE ".dv.sav"

DvModel dv_model(uint32_t fp);
const char *dv_title(DvModel model, uint32_t edition);
uint32_t dv_edition(FILE *rom, DvModel model);
uint16_t dv_pins(DvModel model, unsigned input);
Digivice *dv_open(const char *file, uint32_t fingerprint, const char **why);
// Optional unshared DMA-capable scratch, aligned for 32-bit data and retained by
// the caller until dv_close. An absent or small buffer uses normal allocation.
Digivice *dv_open_fast(const char *file,uint32_t fingerprint,const char **why,void *scratch,size_t bytes);
bool dv_fast_memory(const Digivice *d);
// Worker only. Read at a DV_FRAME / DV_STAGED boundary.
bool dv_selector_frame(const Digivice *d);
typedef struct { unsigned periods,overruns,repaid_ticks,turns,limited; } DvTiming;
DvTiming dv_timing(const Digivice *d);
void dv_resync(Digivice *d);
void dv_close(Digivice *d);
bool dv_save(Digivice *d, const char *path);
bool dv_load(Digivice *d, const char *path);
int dv_run(Digivice *d, unsigned elapsed_us, unsigned keys, unsigned budget);
// Called only by the guest worker. Reading completes the timed TX turn.
DmcPins dv_link_pins(Digivice *d,bool attached);
bool dv_contact_read(Digivice *d,uint8_t service,uint8_t bytes[DMC_PACKET]);
bool dv_contact_write(Digivice *d,uint8_t service,const uint8_t bytes[DMC_PACKET]);
// At DV_FRAME, raise the cartridge's active accelerometer interrupt.
// The core copies the whole batch. False if the guest masked the input.
bool dv_motion_live(Digivice *d, const int16_t xyz[DV_FIFO][3]);
// D-Ark can switch its accelerometer to single-sample data-ready IRQs.
// These calls belong to the emulation worker, including any retry.
bool dv_shake_active(const Digivice *d);
bool dv_shake_sample(Digivice *d,const int16_t xyz[3]);
bool dv_shake_pending(const Digivice *d);
// Only after a native DV_OFF. The ROM consumes 25 readings at 50 Hz.
int dv_motion(Digivice *d, const int16_t xyz[DV_FIFO][3]);
// Park the emulation worker first. Preserve cartridge flash and its save.
void dv_restart(Digivice *d);
// Worker only, between slices. Lend internal blocks to ESP-NOW at contact.
void dv_radio_memory(Digivice *d,bool contact);
// Presentation only. Change shape before starting or with the worker parked.
bool dv_has_mask(const Digivice *d);
void dv_square(Digivice *d,bool enabled);
// The display may be between its object DMA and the completion poll.
bool dv_video_pending(const Digivice *d);
// Sample only after a complete frame or while the guest is parked.
bool dv_battle_pad(const Digivice *d);
// Per-row bounds for the most recent render. Valid until the next
// render. Compare the full image if the previous frame was not consumed.
typedef struct { uint8_t left[DV_SIDE],right[DV_SIDE]; } DvBounds;
const DvBounds *dv_bounds(const Digivice *d);
const uint16_t *dv_display(const Digivice *d);
// Realtime worker only. Keep due_us minus the result for the next slice.
bool dv_prefetch(Digivice *d,unsigned elapsed_us);
unsigned dv_slice_us(const Digivice *d,unsigned due_us);
bool dv_sound_active(const Digivice *d);
bool dv_music_active(const Digivice *d);
bool dv_audio(Digivice *d,unsigned samples,void (*emit)(int16_t));
typedef struct { unsigned cache_kib,page_reads,hits,misses,voice,music,io_ms,io_peak_us,dma_kib,stream_gap[2],recovered,warm_count,warm_peak; } DvStats;
DvStats dv_stats(const Digivice *d);
// Wall time of the last native composition, including any tile reads.
// Excludes guest execution, panel transfer and display-only tweening.
uint32_t dv_last_render_us(const Digivice *d);
uint32_t dv_pc(const Digivice *d);
const char *dv_stop_reason(const Digivice *d);
#ifdef __cplusplus
}
#endif
