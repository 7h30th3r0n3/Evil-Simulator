#pragma once
#include <stdint.h>
typedef struct { uint8_t type; uint8_t val[6]; } ble_addr_t;
struct ble_gap_sec_state { unsigned encrypted : 1, authenticated : 1, bonded : 1; unsigned key_size : 5; };
struct ble_gap_conn_desc { ble_gap_sec_state sec_state; ble_addr_t our_id_addr, peer_id_addr, our_ota_addr, peer_ota_addr; uint16_t conn_handle, conn_itvl, conn_latency, supervision_timeout; uint8_t role, master_clock_accuracy; };
struct ble_hs_cfg_t { uint8_t sm_io_cap; unsigned sm_oob_data_flag : 1, sm_bonding : 1, sm_mitm : 1, sm_sc : 1, sm_keypress : 1; uint8_t sm_our_key_dist, sm_their_key_dist; };
#define BLE_OWN_ADDR_PUBLIC 0
#define BLE_OWN_ADDR_RANDOM 1
#define BLE_ADDR_PUBLIC 0
#define BLE_ADDR_RANDOM 1
#define BLE_GAP_CONN_MODE_NON 0
#define BLE_GAP_CONN_MODE_DIR 1
#define BLE_GAP_CONN_MODE_UND 2
#define BLE_ERR_REM_USER_CONN_TERM 0x13
#ifdef __cplusplus
extern "C" {
#endif
extern struct ble_hs_cfg_t ble_hs_cfg;
int ble_hs_is_enabled(void);
int ble_gap_conn_cancel(void);
int ble_store_clear(void);
int ble_store_util_delete_peer(const ble_addr_t* a);
int ble_svc_gap_device_name_set(const char* n);
int ble_svc_gap_device_appearance_set(uint16_t a);
#ifdef __cplusplus
}
#endif
