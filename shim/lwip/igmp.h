#pragma once
#include "netif.h"
static inline err_t igmp_joingroup(const ip4_addr_t*, const ip4_addr_t*) { return ERR_OK; }
static inline err_t igmp_leavegroup(const ip4_addr_t*, const ip4_addr_t*) { return ERR_OK; }
