#pragma once
#include <stdint.h>
typedef int esp_err_t;
#define ESP_OK 0
/* Mock uses IDF's actual public ble_max_act type, and sentinel fields for
 * checking that peer override does not alter anything else. */
typedef struct {
    uint32_t magic;
    uint8_t ble_max_act;
    uint8_t bluetooth_mode;
    uint32_t other;
} esp_bt_controller_config_t;
esp_err_t esp_bt_controller_init(esp_bt_controller_config_t *cfg);
