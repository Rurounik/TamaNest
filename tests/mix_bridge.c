/* App, Online and phone test double. Compile the entire BLE module
 * so a new radio API cannot slip into the phone path unnoticed. */
#include "mix_ctl.inc"
#include "t18_ble.c"
unsigned phone_count(void) {return phones;}
void phone_connect(void) {
    assert(powered && adv && adverts);
    struct ble_gap_event e={.type=BLE_GAP_EVENT_CONNECT,.connect={0,77}};
    adv=0;gap_event(&e,NULL);
    e=(struct ble_gap_event){.type=BLE_GAP_EVENT_SUBSCRIBE,.subscribe={.attr_handle=8,.cur_notify=1}};
    gap_event(&e,NULL);
    e=(struct ble_gap_event){.type=BLE_GAP_EVENT_MTU,.mtu={.conn_handle=77,.value=81}};
    gap_event(&e,NULL);
}
void phone_write(const uint8_t *data,unsigned n) {
    struct os_mbuf m={.len=n};assert(n<=60);memcpy(m.d,data,n);
    struct ble_gatt_access_ctxt ctxt={.op=BLE_GATT_ACCESS_OP_WRITE_CHR,.om=&m};
    assert(!chr_access(77,10,&ctxt,NULL));
}
void phone_verify(const uint8_t *data,unsigned n) {
    assert(notified && last.len==n && !memcmp(data,last.d,n));notified=0;
}
