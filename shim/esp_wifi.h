#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "esp_wifi_types.h"
#include "esp_event.h"
typedef struct { int magic; int static_rx_buf_num, dynamic_rx_buf_num, nvs_enable, static_tx_buf_num, dynamic_tx_buf_num, ampdu_rx_enable, ampdu_tx_enable, rx_ba_win, csi_enable, cache_tx_buf_num, mgmt_sbuf_num; } wifi_init_config_t;
#define WIFI_INIT_CONFIG_DEFAULT() { 0x1F2F3F4F, 10, 32, 1, 0, 32, 1, 1, 6, 1, 0, 32 }
#define ESP_ERR_WIFI_NOT_INIT 0x3001
#define ESP_ERR_WIFI_NOT_STARTED 0x3002
typedef void (*wifi_promiscuous_cb_t)(void* buf, wifi_promiscuous_pkt_type_t type);
typedef void (*wifi_csi_cb_t)(void* ctx, wifi_csi_info_t* data);
#ifdef __cplusplus
extern "C" {
#endif
esp_err_t esp_wifi_init(const wifi_init_config_t* c); esp_err_t esp_wifi_deinit(void);
esp_err_t esp_wifi_start(void); esp_err_t esp_wifi_stop(void);
esp_err_t esp_wifi_connect(void); esp_err_t esp_wifi_disconnect(void);
esp_err_t esp_wifi_set_mode(wifi_mode_t m); esp_err_t esp_wifi_get_mode(wifi_mode_t* m);
esp_err_t esp_wifi_set_storage(wifi_storage_t s); esp_err_t esp_wifi_set_ps(wifi_ps_type_t t);
esp_err_t esp_wifi_set_channel(uint8_t ch, wifi_second_chan_t s); esp_err_t esp_wifi_get_channel(uint8_t* ch, wifi_second_chan_t* s);
esp_err_t esp_wifi_set_promiscuous(bool on); esp_err_t esp_wifi_get_promiscuous(bool* on);
esp_err_t esp_wifi_set_promiscuous_rx_cb(wifi_promiscuous_cb_t cb);
esp_err_t esp_wifi_set_promiscuous_filter(const wifi_promiscuous_filter_t* f); esp_err_t esp_wifi_set_promiscuous_ctrl_filter(const wifi_promiscuous_filter_t* f);
esp_err_t esp_wifi_80211_tx(wifi_interface_t ifx, const void* buf, int len, bool en_sys_seq);
esp_err_t esp_wifi_set_protocol(wifi_interface_t ifx, uint8_t p); esp_err_t esp_wifi_set_bandwidth(wifi_interface_t ifx, wifi_bandwidth_t bw);
esp_err_t esp_wifi_set_mac(wifi_interface_t ifx, const uint8_t mac[6]); esp_err_t esp_wifi_get_mac(wifi_interface_t ifx, uint8_t mac[6]);
esp_err_t esp_wifi_set_max_tx_power(int8_t p); esp_err_t esp_wifi_get_max_tx_power(int8_t* p);
esp_err_t esp_wifi_set_country(const wifi_country_t* c); esp_err_t esp_wifi_set_country_code(const char* c, bool e);
esp_err_t esp_wifi_set_csi(bool on); esp_err_t esp_wifi_set_csi_config(const wifi_csi_config_t* c); esp_err_t esp_wifi_set_csi_rx_cb(wifi_csi_cb_t cb, void* ctx);
esp_err_t esp_wifi_set_config(wifi_interface_t ifx, wifi_config_t* c); esp_err_t esp_wifi_get_config(wifi_interface_t ifx, wifi_config_t* c);
esp_err_t esp_wifi_ap_get_sta_list(wifi_sta_list_t* l); esp_err_t esp_wifi_deauth_sta(uint16_t aid); esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t* r);
esp_err_t esp_wifi_scan_start(const wifi_scan_config_t* c, bool block); esp_err_t esp_wifi_scan_stop(void); esp_err_t esp_wifi_scan_get_ap_num(uint16_t* n); esp_err_t esp_wifi_scan_get_ap_records(uint16_t* n, wifi_ap_record_t* r);
esp_err_t esp_wifi_set_band_mode(wifi_band_mode_t m); esp_err_t esp_wifi_config_80211_tx_rate(wifi_interface_t ifx, wifi_phy_rate_t r);
#ifdef __cplusplus
}
#endif
