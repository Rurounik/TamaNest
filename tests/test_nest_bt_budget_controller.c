/* Separate object, like the actual IDF controller vs NimBLE caller.
 * The GNU linker must redirect calls to the production wrapper. */
#include <assert.h>
#include "esp_bt.h"
unsigned observed_capacity, calls;
esp_err_t controller_return;
esp_err_t esp_bt_controller_init(esp_bt_controller_config_t *cfg){
    calls++;
    assert(cfg && cfg->magic==0xaa55aa55u && cfg->bluetooth_mode==1 && cfg->other==0x11223344u);
    observed_capacity=cfg->ble_max_act;
    return controller_return;
}
