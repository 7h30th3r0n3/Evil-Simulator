#pragma once
#include <mbedtls/md5.h>
#define ESP_ROM_MD5_DIGEST_LEN 16
typedef mbedtls_md5_context md5_context_t;
static inline void esp_rom_md5_init(md5_context_t* c) { mbedtls_md5_init(c); mbedtls_md5_starts(c); }
static inline void esp_rom_md5_update(md5_context_t* c, const void* d, uint32_t n) { mbedtls_md5_update(c, (const unsigned char*)d, n); }
static inline void esp_rom_md5_final(uint8_t* o, md5_context_t* c) { mbedtls_md5_finish(c, o); }
