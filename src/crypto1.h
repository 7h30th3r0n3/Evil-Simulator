#pragma once
// MIFARE Crypto1, card side of the simulated tag. Taken from the firmware (modules/nfc/cap_nfc.h).
#include <stdint.h>
#include <string.h>
#define C1_LF_POLY_ODD  0x29CE5CUL
#define C1_LF_POLY_EVEN 0x870804UL
static const uint8_t C1_ODD_PARITY[256] = {
  1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,
  0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,
  0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,
  1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,
  0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,
  1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,
  1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,
  0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,
};
inline uint8_t c1_even_parity32(uint32_t v){ v^=v>>16; v^=v>>8; return 1 - C1_ODD_PARITY[v&0xFF]; }
inline uint8_t c1_filter(uint32_t x){ uint32_t o=(0xF22C0UL>>(x&0xF))&16; o|=(0x6C9C0UL>>((x>>4)&0xF))&8;
  o|=(0x3C8B0UL>>((x>>8)&0xF))&4; o|=(0x1E458UL>>((x>>12)&0xF))&2; o|=(0x0D938UL>>((x>>16)&0xF))&1;
  return (0xEC57E80AUL>>o)&1; }
inline uint32_t c1_swapendian32(uint32_t x){ x=((x>>8)&0x00FF00FF)|((x&0x00FF00FF)<<8); return (x>>16)|(x<<16); }
struct Crypto1State { uint32_t odd, even; };
inline void c1_init(Crypto1State& c, uint64_t key){ c.odd=0; c.even=0;
  for (int i=47;i>0;i-=2){ c.odd=((c.odd<<1)|((key>>((i-1)^7))&1))&0xFFFFFF; c.even=((c.even<<1)|((key>>(i^7))&1))&0xFFFFFF; } }
inline uint8_t c1_bit(Crypto1State& c, uint8_t inp, bool enc){ uint8_t out=c1_filter(c.odd);
  uint32_t feed=(out&(enc?1:0)); feed^=(inp&1); feed^=C1_LF_POLY_ODD&c.odd; feed^=C1_LF_POLY_EVEN&c.even;
  c.even=((c.even<<1)|c1_even_parity32(feed))&0xFFFFFF; uint32_t t=c.odd; c.odd=c.even; c.even=t; return out; }
inline uint8_t c1_byte(Crypto1State& c, uint8_t inp, bool enc){ uint8_t o=0; for(int i=0;i<8;i++) o|=c1_bit(c,(inp>>i)&1,enc)<<i; return o; }
inline uint32_t c1_word(Crypto1State& c, uint32_t inp, bool enc){ uint32_t o=0; for(int i=0;i<32;i++) o|=(uint32_t)c1_bit(c,(inp>>(i^24))&1,enc)<<(24^i); return o; }
inline uint32_t c1_prng_successor(uint32_t x, int n){ x=c1_swapendian32(x);
  for(int i=0;i<n;i++) x=((x>>1)|((((x>>16)^(x>>18)^(x>>19)^(x>>21))&1)<<31)); return c1_swapendian32(x); }
inline uint16_t c1_iso14443a_crc(const uint8_t* d, int len){ uint16_t crc=0x6363;
  for(int i=0;i<len;i++){ uint8_t b=d[i]^(crc&0xFF); b^=(b<<4)&0xFF; crc=(crc>>8)^((uint16_t)b<<8)^((uint16_t)b<<3)^(b>>4); } return crc; }
