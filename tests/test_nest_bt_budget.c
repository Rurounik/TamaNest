#include <assert.h>
#include <stdio.h>
#include "esp_bt.h"
#include "nest_bt_budget.h"
extern unsigned observed_capacity,calls;
extern esp_err_t controller_return;
static int sdk_nimble_port_init(unsigned capacity){
    esp_bt_controller_config_t cfg={.magic=0xaa55aa55u,.ble_max_act=capacity,.bluetooth_mode=1,.other=0x11223344u};
    return esp_bt_controller_init(&cfg);
}
int main(void){
    /* Ordinary callers (phone/4U) retain the old SDK capacity. */
    assert(sdk_nimble_port_init(2)==0 && observed_capacity==2);
    nest_bt_budget_begin();
    assert(sdk_nimble_port_init(2)==0 && observed_capacity==6);
    assert(nest_bt_budget_end());
    assert(sdk_nimble_port_init(2)==0 && observed_capacity==2);
    /* Failure can't leak the request into the next mode; existing larger
     * capacity must not be reduced. No controller init means no success. */
    nest_bt_budget_begin();controller_return=257;
    assert(sdk_nimble_port_init(2)==257 && observed_capacity==6);
    assert(!nest_bt_budget_end());controller_return=0;
    assert(sdk_nimble_port_init(2)==0 && observed_capacity==2);
    nest_bt_budget_begin();assert(!nest_bt_budget_end());
    nest_bt_budget_begin();
    assert(sdk_nimble_port_init(8)==0 && observed_capacity==8);
    assert(nest_bt_budget_end());
    assert(sdk_nimble_port_init(2)==0 && observed_capacity==2);
    assert(calls==7);
    puts("PASS GNU linker wrap: peer 2->6, other modes 2->2, error/scope cleanup, larger capacity preserved");
    return 0;
}
