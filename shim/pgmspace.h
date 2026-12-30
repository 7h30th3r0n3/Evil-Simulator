#pragma once
#include <string.h>
#include <stdint.h>
typedef void prog_void; typedef char prog_char; typedef uint8_t prog_uint8_t;
#define PROGMEM
#define PGM_P const char*
#define PGM_VOID_P const void*
#define PSTR(s) (s)
#define FPSTR(p) (reinterpret_cast<const __FlashStringHelper*>(p))
#define pgm_read_byte(a) (*(const unsigned char*)(a))
#define pgm_read_word(a) (*(const unsigned short*)(a))
#define pgm_read_dword(a) (*(const uint32_t*)(a))
#define pgm_read_float(a) (*(const float*)(a))
#define pgm_read_ptr(a) (*(const void* const*)(a))
#define memcpy_P memcpy
#define memcmp_P memcmp
#define strcpy_P strcpy
#define strncpy_P strncpy
#define strcat_P strcat
#define strcmp_P strcmp
#define strncmp_P strncmp
#define strcasecmp_P strcasecmp
#define strlen_P strlen
#define strstr_P strstr
#define sprintf_P sprintf
#define snprintf_P snprintf
#define vsnprintf_P vsnprintf
#define memccpy_P memccpy
#ifndef ACCESSPERMS
#define ACCESSPERMS 0777
#endif
