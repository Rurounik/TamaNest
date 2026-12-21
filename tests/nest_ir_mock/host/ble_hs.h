#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#define BLE_HS_CONN_HANDLE_NONE 0xffff
#define BLE_HS_EDONE 14
#define BLE_HS_ENOMEM 6
#define BLE_HS_EBUSY 15
#define BLE_HS_EAGAIN 1
#define BLE_HS_EALREADY 2
#define BLE_HS_FOREVER -1
#define BLE_ATT_ERR_UNLIKELY 14
#define BLE_GATT_ACCESS_OP_WRITE_CHR 1
#define BLE_GATT_CHR_F_WRITE 8
#define BLE_GATT_CHR_F_INDICATE 32
#define BLE_GATT_SVC_TYPE_PRIMARY 1
#define BLE_HS_ADV_F_DISC_GEN 2
#define BLE_HS_ADV_F_BREDR_UNSUP 4
#define BLE_GAP_CONN_MODE_UND 2
#define BLE_GAP_DISC_MODE_GEN 2
#define BLE_HCI_ADV_RPT_EVTYPE_ADV_IND 0
#define BLE_ERR_REM_USER_CONN_TERM 0x13
enum { BLE_GAP_EVENT_DISC=1, BLE_GAP_EVENT_CONNECT, BLE_GAP_EVENT_DISCONNECT, BLE_GAP_EVENT_SUBSCRIBE, BLE_GAP_EVENT_NOTIFY_RX, BLE_GAP_EVENT_NOTIFY_TX, BLE_GAP_EVENT_ADV_COMPLETE, BLE_GAP_EVENT_DISC_COMPLETE, BLE_GAP_EVENT_MTU };
typedef struct {uint8_t type;} ble_uuid_t;
typedef struct {ble_uuid_t u;uint16_t value;} ble_uuid16_t;
typedef struct {ble_uuid_t u;uint8_t value[16];} ble_uuid128_t;
typedef union {ble_uuid_t u;ble_uuid16_t u16;ble_uuid128_t u128;} ble_uuid_any_t;
#define BLE_UUID128_INIT(...) {.u={128},.value={__VA_ARGS__}}
#define BLE_UUID16_DECLARE(x) (&(ble_uuid16_t){.u={16},.value=(x)}.u)
typedef struct {uint8_t type,val[6];} ble_addr_t;
struct os_mbuf {uint16_t len;uint8_t d[244];};
#define OS_MBUF_PKTLEN(x) ((x)->len)
struct ble_gatt_access_ctxt {uint8_t op;struct os_mbuf *om;};
struct ble_gatt_chr_def {const ble_uuid_t *uuid;int(*access_cb)(uint16_t,uint16_t,struct ble_gatt_access_ctxt*,void*);uint16_t flags;uint16_t *val_handle;};
struct ble_gatt_svc_def {uint8_t type;const ble_uuid_t *uuid;const struct ble_gatt_chr_def *characteristics;};
struct ble_gatt_error {int status;};
struct ble_gatt_attr {uint16_t handle;struct os_mbuf *om;};
struct ble_gatt_svc {uint16_t start_handle,end_handle;ble_uuid_any_t uuid;};
struct ble_gatt_chr {uint16_t def_handle,val_handle;uint8_t properties;ble_uuid_any_t uuid;};
struct ble_gatt_dsc {uint16_t handle;ble_uuid_any_t uuid;};
struct ble_hs_adv_fields {uint8_t flags;const uint8_t *name;uint8_t name_len,name_is_complete;const ble_uuid16_t *uuids16;uint8_t num_uuids16,uuids16_is_complete;const ble_uuid128_t *uuids128;uint8_t num_uuids128,uuids128_is_complete;};
struct ble_gap_adv_params {uint8_t conn_mode,disc_mode;uint16_t itvl_min,itvl_max;};
struct ble_gap_disc_params {uint16_t itvl,window;uint8_t passive,filter_duplicates;};
struct ble_gap_conn_params {uint16_t scan_itvl,scan_window,itvl_min,itvl_max,latency,supervision_timeout,min_ce_len,max_ce_len;};
struct ble_gap_disc_desc {uint8_t event_type,length_data;ble_addr_t addr;const uint8_t *data;};
struct ble_gap_event {
 int type;
 union {
  struct ble_gap_disc_desc disc;
  struct {int status;uint16_t conn_handle;} connect;
  struct {int reason;} disconnect;
  struct {uint16_t conn_handle,value;} mtu;
  struct {uint16_t conn_handle,attr_handle;uint8_t cur_indicate,cur_notify;} subscribe;
  struct {uint16_t conn_handle,attr_handle;struct os_mbuf *om;uint8_t indication;} notify_rx;
  struct {uint16_t conn_handle,attr_handle;int status;uint8_t indication;} notify_tx;
 };
};
typedef int gap_fn(struct ble_gap_event*,void*);
typedef int ble_gatt_mtu_fn(uint16_t,const struct ble_gatt_error*,uint16_t,void*);
int ble_gattc_exchange_mtu(uint16_t,ble_gatt_mtu_fn*,void*);
typedef int svc_fn(uint16_t,const struct ble_gatt_error*,const struct ble_gatt_svc*,void*);
typedef int chr_fn(uint16_t,const struct ble_gatt_error*,const struct ble_gatt_chr*,void*);
typedef int dsc_fn(uint16_t,const struct ble_gatt_error*,uint16_t,const struct ble_gatt_dsc*,void*);
typedef int attr_fn(uint16_t,const struct ble_gatt_error*,struct ble_gatt_attr*,void*);
int ble_uuid_cmp(const ble_uuid_t*,const ble_uuid_t*);
int ble_gatts_count_cfg(const struct ble_gatt_svc_def*);
int ble_gatts_add_svcs(const struct ble_gatt_svc_def*);
int ble_hs_id_copy_addr(uint8_t,uint8_t*,int*);
int ble_hs_adv_parse_fields(struct ble_hs_adv_fields*,const uint8_t*,uint8_t);
int ble_hs_mbuf_to_flat(const struct os_mbuf*,void*,uint16_t,uint16_t*);
struct os_mbuf *ble_hs_mbuf_from_flat(const void*,uint16_t);
int ble_gap_adv_set_fields(const struct ble_hs_adv_fields*);
int ble_gap_adv_start(uint8_t,const ble_addr_t*,int32_t,const struct ble_gap_adv_params*,gap_fn*,void*);
int ble_gap_adv_stop(void);
int ble_gap_adv_active(void);
int ble_gap_disc(uint8_t,int32_t,const struct ble_gap_disc_params*,gap_fn*,void*);
int ble_gap_disc_active(void);
int ble_gap_disc_cancel(void);
int ble_gap_connect(uint8_t,const ble_addr_t*,int32_t,const struct ble_gap_conn_params*,gap_fn*,void*);
int ble_gap_conn_active(void);
int ble_gap_conn_cancel(void);
int ble_gap_terminate(uint16_t,uint8_t);
int ble_gap_set_data_len(uint16_t,uint16_t,uint16_t);
int ble_gattc_disc_svc_by_uuid(uint16_t,const ble_uuid_t*,svc_fn*,void*);
int ble_gattc_disc_all_chrs(uint16_t,uint16_t,uint16_t,chr_fn*,void*);
int ble_gattc_disc_all_dscs(uint16_t,uint16_t,uint16_t,dsc_fn*,void*);
int ble_gattc_write_flat(uint16_t,uint16_t,const void*,uint16_t,attr_fn*,void*);
int ble_gatts_indicate_custom(uint16_t,uint16_t,struct os_mbuf*);
