/* Vintage Classics: independent R3k runtime from the owner-supplied source tree.
 * Included only on LCD154 with TN_OUR_CLASSICS. The original Wavie Classic engine is not compiled. No ROM or save migration. */
#include "classic_runtime.inc"

static void our_classics_menu(void)
{
    if (!s_vintage_stack_ok) { cl_msg("CLASSIC TMGC","UI RAM LOW","CHECK USB LOG"); return; }
    if (s_emu_running || s_emu_task_alive || s_emu || s_t18 || s_cls) {
        ESP_LOGE(TAG, "[VINTAGE] Refusing to enter while another engine owns resources");
        return;
    }
    s_vintage_active = true;
    s_vintage_audio = CL_AUDIO_ORIGINAL;
    ESP_LOGI(TAG, "[VINTAGE] Enter: /sdcard/classics (independent runtime)");
    vintage_menu_impl();
    s_pmm_b_hold_inhibit = false;
    s_vintage_audio = CL_AUDIO_ORIGINAL;
    s_vintage_active = false;
    ESP_LOGI(TAG, "[VINTAGE] Return to TamaNest launcher");
}
