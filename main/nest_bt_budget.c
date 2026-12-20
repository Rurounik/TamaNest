/* R06: ESP-IDF v6.1 public controller configuration.
 *
 * At the pinned IDF commit fff9895c82d744c7237be8847347bdd1b07c6643 the
 * ESP32-S3 uses the esp32c3 controller implementation. The public
 * esp_bt_controller_config_t::ble_max_act accepts 1..10 and bt.c forwards
 * that config to btdm_controller_init(). The NimBLE port initializes it
 * from the SDK defaults. Override only the peer session's local config
 * through the GNU linker's --wrap; no SDK sources/config are edited.
 */
#include "nest_bt_budget.h"
#include "esp_bt.h"
#include "esp_log.h"

static bool requested, applied;
static const char *TAG="NestIR";
extern esp_err_t __real_esp_bt_controller_init(esp_bt_controller_config_t *cfg);

void nest_bt_budget_begin(void){
    __atomic_store_n(&applied,false,__ATOMIC_RELAXED);
    __atomic_store_n(&requested,true,__ATOMIC_RELEASE);
}
bool nest_bt_budget_end(void){
    __atomic_store_n(&requested,false,__ATOMIC_RELEASE);
    return __atomic_exchange_n(&applied,false,__ATOMIC_ACQ_REL);
}
esp_err_t __wrap_esp_bt_controller_init(esp_bt_controller_config_t *cfg){
    if(!cfg || !__atomic_load_n(&requested,__ATOMIC_ACQUIRE))
        return __real_esp_bt_controller_init(cfg);
    unsigned previous=cfg->ble_max_act;
    if(cfg->ble_max_act<NEST_BT_PEER_ACTIVITIES)
        cfg->ble_max_act=NEST_BT_PEER_ACTIVITIES;
    ESP_LOGI(TAG,"R06 peer controller activities: %u -> %u (1 GATT connection)",
             previous,(unsigned)cfg->ble_max_act);
    esp_err_t rc=__real_esp_bt_controller_init(cfg);
    if(rc==ESP_OK)__atomic_store_n(&applied,true,__ATOMIC_RELEASE);
    else ESP_LOGW(TAG,"R06 peer controller init rejected: %d",(int)rc);
    return rc;
}
