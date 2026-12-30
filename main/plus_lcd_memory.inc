// SPDX-License-Identifier: GPL-3.0-or-later
// LCD 1.54 only. The LCD driver owns both of its DMA strips throughout a
// game. Free space for the station and TLS without taking either strip.
// The UI has the emulator parked, presentation drained and autosave idle.
static bool plus_lcd_external;

static bool plus_lcd_move(uint32_t caps)
{
    Emu *old=s_emu;
#ifdef TN_ID_TASK
    if(!s_date_plus && !id_kind)return false;
#else
    if(!s_date_plus)return false;
#endif
    if(!old || old!=s_emu_buf || !s_emu_parked || s_present_on ||
       s_emu_lent || s_bt_lent || s_snap_req || s_save_hold || irl_plus)return false;
    Emu *next=heap_caps_malloc(sizeof(*next),caps|MALLOC_CAP_8BIT);
    if(!next)return false;
    memcpy(next,old,sizeof(*next));
    // The colour interpreter can fetch instructions from guest RAM. Its
    // current window and date pointer may refer to the old allocation.
    // ROM, overlay slots and LCD GRAM have independent allocations.
    uintptr_t delta=(uintptr_t)old->fw_ptr-(uintptr_t)old;
    if(delta<sizeof(*old))next->fw_ptr=(const uint8_t *)next+delta;
    delta=(uintptr_t)s_date-(uintptr_t)old;
    if(delta<sizeof(*old))s_date=(uint8_t *)next+delta;
    s_emu_buf=next;
    s_emu=next;
    heap_caps_free(old);
    return true;
}
static void plus_lcd_reserve(void)
{
    if(esp_ptr_internal(s_emu))
        plus_lcd_external=plus_lcd_move(MALLOC_CAP_SPIRAM);
    ESP_LOGW(TAG,"[R87 LCD] before Wi-Fi: moved=%d internal=%u largest=%u external=%u",
        plus_lcd_external,(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}
static void plus_lcd_restore(void)
{
    if(!plus_lcd_external)return;
    for(unsigned i=0;i<8;i++){
        if(plus_lcd_move(MALLOC_CAP_INTERNAL)){
            plus_lcd_external=false;
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    // A fragmented heap cannot cost the user the current game.
    ESP_LOGW(TAG,"[R87 LCD] keeping the running guest in PSRAM");
}
