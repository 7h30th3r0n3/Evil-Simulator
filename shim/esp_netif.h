#pragma once
#include "esp_err.h"
#include "lwip/ip_addr.h"
struct esp_netif_obj; typedef struct esp_netif_obj esp_netif_t;
#include "esp_netif_ip_addr.h"
typedef struct { esp_ip4_addr_t ip, netmask, gw; } esp_netif_ip_info_t;
#ifdef __cplusplus
extern "C" {
#endif
esp_err_t esp_netif_init(void);
esp_netif_t* esp_netif_get_handle_from_ifkey(const char* k);
esp_err_t esp_netif_dhcps_start(esp_netif_t* n); esp_err_t esp_netif_dhcps_stop(esp_netif_t* n);
esp_err_t esp_netif_dhcpc_start(esp_netif_t* n); esp_err_t esp_netif_dhcpc_stop(esp_netif_t* n);
esp_err_t esp_netif_get_ip_info(esp_netif_t* n, esp_netif_ip_info_t* i); esp_err_t esp_netif_set_ip_info(esp_netif_t* n, const esp_netif_ip_info_t* i);
#ifdef __cplusplus
}
#endif
