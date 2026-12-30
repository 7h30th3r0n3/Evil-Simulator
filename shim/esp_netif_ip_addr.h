#pragma once
#include <stdint.h>
typedef struct { uint32_t addr; } esp_ip4_addr_t;
typedef struct { uint32_t addr[4]; uint8_t zone; } esp_ip6_addr_t;
typedef struct { union { esp_ip6_addr_t ip6; esp_ip4_addr_t ip4; } u_addr; uint8_t type; } esp_ip_addr_t;
typedef enum { ESP_IP6_ADDR_IS_UNKNOWN, ESP_IP6_ADDR_IS_GLOBAL, ESP_IP6_ADDR_IS_LINK_LOCAL, ESP_IP6_ADDR_IS_SITE_LOCAL, ESP_IP6_ADDR_IS_UNIQUE_LOCAL, ESP_IP6_ADDR_IS_IPV4_MAPPED_IPV6 } esp_ip6_addr_type_t;
#define ESP_IPADDR_TYPE_V4 0
#define ESP_IPADDR_TYPE_V6 6
#define IPSTR "%d.%d.%d.%d"
#define esp_ip4_addr_get_byte(p, i) (((const uint8_t*)(&(p)->addr))[i])
#define IP2STR(p) esp_ip4_addr_get_byte(p, 0), esp_ip4_addr_get_byte(p, 1), esp_ip4_addr_get_byte(p, 2), esp_ip4_addr_get_byte(p, 3)
static inline esp_ip6_addr_type_t esp_netif_ip6_get_addr_type(esp_ip6_addr_t*) { return ESP_IP6_ADDR_IS_UNKNOWN; }
