#pragma once
#include "ip_addr.h"
struct netif; 
struct netif { struct netif* next; ip_addr_t ip_addr, netmask, gw; u8_t hwaddr[6]; u8_t hwaddr_len; u8_t flags; char name[2]; u8_t num; };
extern struct netif *netif_default, *netif_list;
#define netif_ip4_addr(n) (&((n)->ip_addr.u_addr.ip4))
