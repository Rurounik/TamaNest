// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A dark backlight is not confirmation that the panel accepted SLPIN.
// Both board IO adapters serialize this command with outstanding transfers.
static bool s_panel_sleep_ok;
static bool nest_panel_command(uint8_t cmd)
{
    if (panel_cmd(cmd) == ESP_OK) return true;
    vTaskDelay(pdMS_TO_TICKS(2));
    return panel_cmd(cmd) == ESP_OK;
}
static void panel_sleep(void)
{
    if (s_panel_asleep) return;
    bool off = nest_panel_command(0x28);
    s_panel_sleep_ok = nest_panel_command(0x10) && off;
    // Always run the wake sequence, even after a partial transaction.
    s_panel_asleep = true;
    s_panel_t = esp_timer_get_time();
}
