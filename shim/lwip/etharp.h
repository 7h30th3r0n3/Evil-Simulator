#pragma once
#include "netif.h"
struct eth_addr { u8_t addr[6]; };
#define ARP_TABLE_SIZE 10
#ifdef __cplusplus
extern "C" {
#endif
err_t etharp_request(struct netif* n, const ip4_addr_t* ip);
int etharp_find_addr(struct netif* n, const ip4_addr_t* ip, struct eth_addr** e, const ip4_addr_t** r);
int etharp_get_entry(size_t i, ip4_addr_t** ip, struct netif** n, struct eth_addr** e);
void etharp_cleanup_netif(struct netif* n);
#ifdef __cplusplus
}
#endif
#define LOCK_TCPIP_CORE() ((void)0)
#define UNLOCK_TCPIP_CORE() ((void)0)
