#pragma once
#include <stdlib.h>
#include <stdint.h>
#define MALLOC_CAP_EXEC 1
#define MALLOC_CAP_32BIT 2
#define MALLOC_CAP_8BIT 4
#define MALLOC_CAP_DMA 8
#define MALLOC_CAP_SPIRAM 1024
#define MALLOC_CAP_INTERNAL 2048
#define MALLOC_CAP_DEFAULT 4096
static inline void* heap_caps_malloc(size_t n, uint32_t c) { return (c & MALLOC_CAP_SPIRAM) ? 0 : malloc(n); }
static inline void* heap_caps_calloc(size_t n, size_t s, uint32_t c) { return (c & MALLOC_CAP_SPIRAM) ? 0 : calloc(n, s); }
static inline void* heap_caps_realloc(void* p, size_t n, uint32_t c) { (void)c; return realloc(p, n); }
static inline void heap_caps_free(void* p) { free(p); }
#ifdef __cplusplus
extern "C" {
#endif
size_t heap_caps_get_free_size(uint32_t c);
size_t heap_caps_get_largest_free_block(uint32_t c);
size_t heap_caps_get_minimum_free_size(uint32_t c);
size_t heap_caps_get_total_size(uint32_t c);
#ifdef __cplusplus
}
#endif
static inline bool heap_caps_check_integrity_all(bool) { return true; }
