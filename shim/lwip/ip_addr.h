#pragma once
#include <stdint.h>
#include <stddef.h>
typedef int8_t err_t; typedef uint8_t u8_t; typedef uint16_t u16_t; typedef uint32_t u32_t; typedef int8_t s8_t; typedef int16_t s16_t; typedef int32_t s32_t;
#define ERR_OK 0
#define ERR_MEM -1
#define ERR_ABRT -13
typedef struct ip4_addr { u32_t addr; } ip4_addr_t;
typedef struct { u32_t addr[4]; u8_t zone; } ip6_addr_t;
typedef struct ip_addr { union { ip6_addr_t ip6; ip4_addr_t ip4; } u_addr; u8_t type; } ip_addr_t;
#define IPADDR_TYPE_V6 6
#define IPADDR_TYPE_ANY 46
#define IP_IS_V4(a) ((a)->type == IPADDR_TYPE_V4)
#define IPADDR_TYPE_V4 0
#define IP4_ADDR(p, a, b, c, d) ((p)->addr = (u32_t)(a) | ((u32_t)(b) << 8) | ((u32_t)(c) << 16) | ((u32_t)(d) << 24))
#define ip4_addr_get_u32(p) ((p)->addr)
#define ip4_addr_set_u32(p, v) ((p)->addr = (v))
#define ip_2_ip4(p) (&((p)->u_addr.ip4))
#define ip4_addr1(p) ((u8_t)((p)->addr))
#define ip4_addr2(p) ((u8_t)((p)->addr >> 8))
#define ip4_addr3(p) ((u8_t)((p)->addr >> 16))
#define ip4_addr4(p) ((u8_t)((p)->addr >> 24))
#ifdef __cplusplus
extern "C" {
#endif
char* ip4addr_ntoa(const ip4_addr_t* a);
#ifdef __cplusplus
}
#endif
#define ipaddr_ntoa(a) ip4addr_ntoa((const ip4_addr_t*)(a))
#define PP_HTONS(x) ((u16_t)((((x) & 0xff) << 8) | (((x) >> 8) & 0xff)))
#define lwip_htons PP_HTONS
#define lwip_ntohs PP_HTONS
#define lwip_htonl __builtin_bswap32
#define lwip_ntohl __builtin_bswap32
#ifndef htons
#define htons PP_HTONS
#define ntohs PP_HTONS
#define htonl __builtin_bswap32
#define ntohl __builtin_bswap32
#endif
#define IP6_NO_ZONE 0
#define LWIP_IPV6_SCOPES 1
