#include "tc.h"

/* Valid only for the code in this instance's work RAM. */
static const Emu *mix_owner;
static uint32_t mix_layer_count;
static bool mix_wrap_ok;

TC_INIT void tc_profile_idl(DeviceProfile *d)
{
    memset(d, 0, sizeof *d);
    d->rom_base = 0x02000000u; d->rom_size = 0x00800000u;
    d->a0ram_base = 0x00000000u; d->a0ram_size = 0x00008000u;
    d->ivram_base = 0x00080000u; d->ivram_size = 0x00003000u;
    d->dstram_base = 0x00084000u; d->dstram_size = 0x00001000u;
    d->io_base = 0x00300000u; d->io_end = 0x00302000u; d->io_size = 0x2000u;
    d->lcd_cmd_addr = 0x00600000u; d->lcd_data_addr = 0x00600001u;
    d->flash_top_boot = false;
    d->debug_strap_high = false;
    d->has_sleep_flag = true; d->sleep_flag = 0x00000FD8u;
    d->ttbr_reset = 0x02400000u;
    d->osc3_hz = 18432000u;
}

TcPsState *tc_ps_state;
TC_INIT void tc_profile_ps_unit(DeviceProfile *d, unsigned unit)
{
    tc_profile_idl(d);
    d->ps_unit = unit;
    d->sleep_flag = 0;
    d->has_sleep_flag = false;
    if (unit == TC_PS_STATION) {
        d->rom_base = 0x00800000u;
        d->ttbr_reset = 0x00C00000u;
    }
}

TC_INIT void tc_profile_mix(DeviceProfile *d)
{
    tc_profile_idl(d);
    d->ttbr_reset = d->rom_base;
    d->osc3_hz = 30000000u; /* provisional, T8 reloads 74/184 for ~10/100 ms */
    d->flash_top_boot = true;
    d->has_sleep_flag = false;
    d->sleep_flag = 0;
}

TC_INIT void tc_profile_plus_color(DeviceProfile *d)
{
    memset(d, 0, sizeof *d);
    d->rom_base = 0x00C00000u; d->rom_size = 0x00400000u;
    d->a0ram_base = 0x00000000u; d->a0ram_size = 0x00008000u;
    d->ivram_base = 0x00080000u; d->ivram_size = 0x00003000u;
    d->dstram_base = 0x00084000u; d->dstram_size = 0x00001000u;
    d->io_base = 0x00300000u; d->io_end = 0x00302000u; d->io_size = 0x2000u;
    d->lcd_cmd_addr = 0x00600000u; d->lcd_data_addr = 0x00600001u;
    d->flash_top_boot = true;
#ifdef TC_STRAP_TEST
    d->debug_strap_high = false;   /* test only */
#else
    d->debug_strap_high = true;
#endif
    d->has_sleep_flag = true; d->sleep_flag = 0x00000368u;
    d->ttbr_reset = 0x00C00000u;
    d->osc3_hz = 20000000u;
    d->ir_gpio = true; d->ir_gpio_rx_bit = 5;
}

/* Tamagotchi iD and iD Melody (2026-11-22, from tamaemu's "id" / "id-melody" profiles): Plus Color's memory map
 * (4 MB NOR at 0xC00000, vectors at its base) but the iD family's 18.432 MHz clock, retail debug strap like iD L,
 * and UART IR. (TamaNest 2026-12-20) 8 KB parameter sectors at the TOP like the Plus Color (tamaemu has none): the iD
 * keeps a downloaded item at 0x3F0000 and its pet at 0x3FE000 in the same 64 KB, and erases only the pet's 8 KB when
 * it saves (after a connection); with one 64 KB sector that erase wiped the item and the home screen hung. */
TC_INIT void tc_profile_id(DeviceProfile *d, bool melody)
{
    tc_profile_plus_color(d);
    d->debug_strap_high = false;
    d->sleep_flag = melody ? 0x000011E0u : 0x00000EFCu;
    d->osc3_hz = 18432000u;
    d->ir_gpio = false; d->ir_gpio_rx_bit = 0;
}

TC_INIT void tc_init(Emu *e, const uint8_t *rom_xip, uint16_t (*gram)[GRAM_W], uint8_t *ovl_pool, int slots)
{
    DeviceProfile d = e->dev;
    mix_owner = NULL;
    mix_layer_count = 0;
    memset(e, 0, sizeof *e);
    e->dev = d;
    e->rom = rom_xip;
    e->rom_fast = rom_xip; e->rom_fast_len = 0;
    e->par_base = d.flash_top_boot ? d.rom_size - 0x10000u : 0;
    if (rom_xip) tc_rom_linear(e, rom_xip);
    e->lcd.gram = gram;
    for (int i = 0; i < OVL_SLOTS; i++) { e->ovl.base[i] = 0xFFFFFFFFu; e->ovl.mem[i] = 0; }
    if (tc_is_mix(e)) {
        _Static_assert((OVL_SLOTS - MIX_SLOTS) * OVL_SIZE == 32768, "M!X upper RAM");
        if (!ovl_pool || slots < OVL_SLOTS) { e->stopped = true; return; }
        slots = MIX_SLOTS;
        memset(ovl_pool + slots * OVL_SIZE, 0, 32768);
    }
    for (int i = 0; i < slots && i < OVL_SLOTS; i++) e->ovl.mem[i] = ovl_pool + (uint32_t)i * OVL_SIZE;
    e->ovl.n = 0;
    e->lcd.xe = 131; e->lcd.ye = 161;
    if (d.ps_unit) {
        if (!tc_ps_state) { e->stopped=true; return; }
        pd_clear();
        memset(tc_ps_state,0,sizeof *tc_ps_state);
        e->lcd.xe=TC_PS_H-1; e->lcd.ye=TC_PS_W-1;
        e->lcd.colmod=0x28;
    }
    e->lcd.dx0 = 0; e->lcd.dy0 = 0; e->lcd.dx1 = 127; e->lcd.dy1 = 127;
    e->fw_len = 0; e->fw_lo = 0xFFFFFFFFu;
    periph_init(e);
    cpu_reset(e);
}

uint32_t tc_halt_steps;
TcProf tc_prof;
uint32_t tc_slow_ops;
uint32_t tc_side_ops;
volatile uint32_t tc_idle_events;   /* the game reached an idle loop (frame work done), counted for the display */
int tc_idle_skip = 1;
int tc_use_turbo = 1;
/* (2026-12-11, issue #1) Clock cycles each 16-bit instruction word costs. 1 = the old rule (all iD-family games).
 * Plus Color / Hexagontchi: 2 - measured against a real Plus Color's minigames (apple game: falls ~2.0x slower,
 * apples ~1.9x further apart than with 1); the timers keep counting real clock cycles. Set by the launcher. */
int tc_cyc_word = 1;
void (*tc_pc_hook)(uint32_t pc);
volatile uint32_t tc_sleeps;
void (*tc_io_write_hook)(Emu *e);
/* ROM is contiguous from rom (fill the block tables). */
TC_INIT __attribute__((minsize)) void tc_rom_linear(Emu *e, const uint8_t *rom)
{
    for (uint32_t i = 0; i < 128; i++) {
        e->rom_src[i] = (i << 16) < e->dev.rom_size ? rom + (i << 16) : 0;
        e->rom_blk[i] = e->rom_src[i];
    }
    e->rom_blk[e->par_base >> 16] = 0;
}

bool tc_run(Emu *e, uint64_t ziel)
{
    while (e->cycles < ziel) {
        if (e->stopped) return true;
        if (e->halted) {
            if (e->pending_irq || e->wake_req || (!e->halt_hard && e->cycles >= e->wake_at)) {
                e->halted = false;
            } else {
                /* Sleeping CPU: fast forward time in steps instead of cycle by cycle. */
                uint64_t step = ziel - e->cycles;
#ifdef TC_JIT
                { uint32_t nx = periph_next(e); if (step > nx) step = nx; tc_halt_steps++; }
#else
                if (tn4u_exact && tn4u_enabled && tn4u_bump_active &&
                    e->dev.nfc_pn512 && !g_pn.tx && !g_pn.q_n) {
                    uint64_t due=e->last_tick+periph_next(e);
                    uint64_t delta=due>e->cycles?due-e->cycles:1;
                    if(step>delta)step=delta;
                    if(step>20000)step=20000;
                } else if (step > 1024) {
                    /* Long M!X replay slices stop at the next RTC tick. A
                     * hard HALT without a scheduled peripheral IRQ needs
                     * just one mix_tick, including all timer residues. */
                    if (step <= 20000 || step > 30000000 || !tc_is_mix(e) ||
                        !e->halt_hard || e->last_tick != e->cycles ||
                        periph_next(e) != UINT32_MAX) step = 1024;
                }
#endif
                if (!e->halt_hard && e->wake_at > e->cycles && e->wake_at - e->cycles < step) step = e->wake_at - e->cycles;
                if (!step) step = 1;
                e->cycles += step;
                tc_prof.halt_cyc += step;
                periph_tick(e, (uint32_t)(e->cycles - e->last_tick));
                e->last_tick = e->cycles;
                continue;
            }
        }
#ifdef TC_JIT
        if (jit_enabled) { jit_exec(e, ziel); continue; }
#endif
        if (tc_use_turbo) tc_turbo(e, ziel); else tc_exec(e, ziel);
    }
    return e->stopped;
}
