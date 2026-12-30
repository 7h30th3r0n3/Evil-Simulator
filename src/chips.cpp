// The radio chips of the HATs, at SPI register level: CC1101, nRF24L01+, ST25R3916, SX1262,
// and what is around them: remote controls, tags, LoRa nodes. Everything is invented.
#include "ble.h"
#include "crypto1.h"
#include "net.h"
#include "rt.h"
#include <Arduino.h>
#include <RadioLib.h>
#include <SPI.h>
#include <emscripten.h>
#include <mbedtls/aes.h>
#include <deque>
#include <mbedtls/md.h>
extern std::string simModuleName; void simAdvanceUs(uint32_t us); bool simIrq(uint8_t pin); bool simIrqArmed(uint8_t pin); SX1262* simLora();
typedef std::string S; static S rnd(size_t n) { S s(n, 0); esp_fill_random(&s[0], n); return s; }

// ================= CC1101 =================
namespace cc { static uint8_t reg[64]; static int state = 1; static uint8_t hdr; static bool have; static uint32_t txLog = 0;
static float mhz() { return ((reg[0x0D] << 16) | (reg[0x0E] << 8) | reg[0x0F]) * 26.0f / 65536; }
static bool onAir(float f) { uint32_t t = simNowUs() / 1000; auto w = [&](float c, uint32_t per, uint32_t len, uint32_t ph) { return fabsf(f - c) < 0.12f && (t + ph) % per < len; }; return w(433.92f, 2800, 420, 0) || w(433.42f, 7000, 300, 900) || w(868.35f, 4200, 260, 500) || w(868.95f, 6100, 120, 0) || w(315.0f, 5200, 400, 1500) || w(915.0f, 3700, 200, 0); }
static uint8_t rssi() { int d = onAir(mhz()) ? -47 - (int)(esp_random() % 6) : -98 - (int)(esp_random() % 7); return (uint8_t)((d + 74) * 2); }
static void strobe(uint8_t s) { if (s == 0x30) { memset(reg, 0, sizeof reg); state = 1; } else if (s == 0x34) state = 13; else if (s == 0x36 || s == 0x39) state = 1; else if (s == 0x35) { state = 19; uint32_t t = simNowUs() / 1000; if (t - txLog > 1500) { txLog = t; char b[64]; snprintf(b, sizeof b, "Sub-GHz signal sent on %.2f MHz", mhz()); simEvent("lan", b); } } }
static uint8_t xfer(uint8_t d) {
  if (!have) { hdr = d; have = true; uint8_t a = d & 0x3F; if (a >= 0x30 && a <= 0x3D && !(d & 0x40)) { strobe(a); have = false; } return state == 13 ? 0x10 : state == 19 ? 0x20 : 0; }
  uint8_t a = hdr & 0x3F;
  if (hdr & 0x80) { if (a >= 0x30 && a < 0x3E) { switch (a) { case 0x30: return 0; case 0x31: return 0x14; case 0x33: return onAir(mhz()) ? 0x80 | 45 : 5; case 0x34: return rssi(); case 0x35: return state; case 0x38: return onAir(mhz()) ? 0x40 : 0x10; default: return 0; } } uint8_t v = a < 0x30 ? reg[a] : 0xC0; if (hdr & 0x40) hdr = (hdr & 0xC0) | ((a + 1) & 0x3F); return v; }
  if (a < 0x30) reg[a] = d; if (hdr & 0x40 && a < 0x2F) hdr++; return 0;
}
// A remote control near the receiver: each frame is played as edges on GDO0, exactly what the capture ISR expects.
static const uint8_t GDO0 = 15; static std::deque<std::pair<bool, uint32_t>> wave; static uint64_t polled = 0;   // the raw recorder polls the pin instead: it gets the same frame read by read
static void pulse(bool lv, uint32_t us) { if (!simIrqArmed(GDO0)) { wave.push_back({lv, us}); return; } simAdvanceUs(us); simPins[GDO0] = !lv; simIrq(GDO0); }
static void princeton(uint64_t code, int bits, int s, int l, int hdrMult, int reps) { simPins[GDO0] = 0; pulse(false, s * hdrMult); for (int r = 0; r < reps; r++) { for (int i = bits - 1; i >= 0; i--) { bool b = code >> i & 1; pulse(true, b ? l : s); pulse(false, b ? s : l); } pulse(true, s); pulse(false, s * hdrMult); } }
static void came(uint32_t code, int bits, int s, int l, int hdrMult, int reps) { simPins[GDO0] = 0; pulse(false, s * hdrMult); for (int r = 0; r < reps; r++) { pulse(true, s); for (int i = bits - 1; i >= 0; i--) { bool b = code >> i & 1; pulse(false, b ? l : s); pulse(true, b ? s : l); } pulse(false, s * hdrMult); } }
static int level() { polled = simNowUs(); if (state != 13) { wave.clear(); return simPins[GDO0]; } if (wave.empty()) return 0; simAdvanceUs(10); auto& w = wave.front(); bool lv = w.first; if (w.second <= 10) wave.pop_front(); else w.second -= 10; return lv; }
static void remotes() { if (state != 13 || (!simIrqArmed(GDO0) && (simNowUs() - polled > 100000 || !wave.empty()))) return; float f = mhz(); static int n = 0; auto near = [&](float c) { return fabsf(f - c) < 0.2f; };
  if (near(433.92f)) switch (n++ % 4) { case 0: princeton(0x5A3C10 | (1 << (n / 4 % 4)), 24, 390, 1170, 36, 4); break; case 1: came(0x7C4, 12, 320, 640, 56, 4); break; case 2: came(0x2B9, 12, 700, 1400, 36, 3); break; default: princeton(0x91E7 << 8 | 0x35, 24, 390, 1170, 36, 4); }
  else if (near(315.0f)) princeton(0xC40F21, 24, 390, 1170, 36, 4); else if (near(868.35f)) came(0x1F3A66, 24, 350, 700, 47, 3); }
}

// ================= nRF24L01+ =================
namespace nrf { static uint8_t reg[32], hdr; static bool have;
static uint8_t xfer(uint8_t d) { if (!have) { hdr = d; have = true; return 0x0E; } uint8_t r = hdr & 0x1F;
  if ((hdr & 0xE0) == 0x20) { reg[r] = d; return 0; } if (hdr & 0xE0) return 0; if (r != 9) return reg[r];
  int ch = reg[5]; auto wifi = [&](int c) { int x = abs(ch - c); return x < 11 ? 34 - x * 2 : 0; }; int p = 1 + wifi(12) + wifi(37) + wifi(62) * 2 / 3 + (ch == 2 || ch == 26 || ch == 80 ? 45 : 0); return (int)(esp_random() % 100) < p; } }

// ================= ST25R3916 and the object on the reader =================
static int s_tag = 1; extern "C" EMSCRIPTEN_KEEPALIVE void sim_tag(int t) { s_tag = t; }
namespace nfc {
static S hx(const char* h) { return hex(h); } static S crcA(const S& d) { uint16_t c = c1_iso14443a_crc((const uint8_t*)d.data(), d.size()); return d + (char)(c & 0xFF) + (char)(c >> 8); }
static S tlv(const char* tag, const S& v) { S o = hx(tag); if (v.size() > 127) o += '\x81'; o += (char)v.size(); return o + v; }
struct Tag { S uid; S atqa; uint8_t sak; }; static const Tag kTags[] = {{"", "", 0}, {hx("04A1B2C3D45E80"), hx("4400"), 0x00}, {hx("DE1A2B3C"), hx("0400"), 0x08}, {hx("08F1E2D3"), hx("0400"), 0x20}};
static S ntag, classic; static uint32_t s_cnt = 7;
static void fill() {
  if (!ntag.empty()) return; const S u = kTags[1].uid; ntag.assign(135 * 4, 0); S h = u.substr(0, 3) + (char)(0x88 ^ u[0] ^ u[1] ^ u[2]) + u.substr(3) + (char)(u[3] ^ u[4] ^ u[5] ^ u[6]) + hx("48 0000 E1103E00"); ntag.replace(0, h.size(), h);
  S uri = "\x04github.com/7h30th3r0n3/Evil-M5Project", rec = hx("D101") + (char)uri.size() + "U" + uri; S n = "\x03" + S(1, (char)rec.size()) + rec + "\xFE"; ntag.replace(16, n.size(), n); ntag.replace(130 * 4, 16, hx("000000BD 040000FF 00050000 FFFFFFFF"));
  classic.assign(1024, 0); const S c = kTags[2].uid; h = c + (char)(c[0] ^ c[1] ^ c[2] ^ c[3]) + hx("080400") + "SIMULATE"; classic.replace(0, 16, h.substr(0, 16)); classic.replace(16, 16, "EVIL-LAB BADGE  "); classic.replace(64, 32, "DOOR 2B LEVEL 1 VALID 2027-06-30");
  for (int s = 0; s < 16; s++) { S k = hx(s == 1 ? "A0A1A2A3A4A5" : s == 2 ? "D3F7D3F7D3F7" : "FFFFFFFFFFFF"); classic.replace(s * 64 + 48, 16, k + hx("FF078069") + hx("FFFFFFFFFFFF")); }
}
static S apdu(const S& a) {   // payment card with the public test number 4111 1111 1111 1111
  const S OK = hx("9000"); uint8_t ins = a.size() > 1 ? a[1] : 0;
  if (ins == 0xA4) { S n = a.size() > 5 ? a.substr(5, (uint8_t)a[4]) : ""; if (n == "2PAY.SYS.DDF01") return tlv("6F", tlv("84", n) + tlv("A5", tlv("BF0C", tlv("61", tlv("4F", hx("A0000000031010")) + tlv("50", "VISA TEST") + tlv("87", hx("01")))))) + OK; if (n == hx("A0000000031010")) return tlv("6F", tlv("84", n) + tlv("A5", tlv("50", "VISA TEST") + tlv("5F2D", "en") + tlv("9F38", hx("9F6604 9F0206 9F3704 5F2A02")))) + OK; return hx("6A82"); }
  if (ins == 0xA8) return tlv("77", tlv("82", hx("2000")) + tlv("94", hx("08010100"))) + OK;
  if (ins == 0xB2) { if (a[2] != 1 || ((uint8_t)a[3] >> 3) != 1) return hx("6A83"); return tlv("70", tlv("5A", hx("4111111111111111")) + tlv("5F24", hx("281231")) + tlv("5F25", hx("250101")) + tlv("5F20", "SIMULATED/CARD") + tlv("5F34", hx("01")) + tlv("5F28", hx("0250")) + tlv("9F07", hx("FF00")) + tlv("57", hx("4111111111111111D28122010000000000000F"))) + OK; }
  if (ins == 0xCA) { if ((uint8_t)a[3] == 0x36) return hx("9F3602002A9000"); if ((uint8_t)a[3] == 0x17) return hx("9F1701039000"); } return hx("6D00");
}
static int sel = 0; static bool dep = false; static Crypto1State cr; static int mf = 0; static uint32_t nt; static int wrBlk = -1;   // mf: 0 plain, 1 waiting nr/ar, 2 encrypted
static S pack(const S& d) { uint8_t o[40] = {0}; int t = 0; for (uint8_t b : d) { uint8_t k = c1_byte(cr, 0, false); uint8_t e = k ^ b, p = (c1_filter(cr.odd) ^ C1_ODD_PARITY[b]) & 1; for (int i = 0; i < 8; i++, t++) if (e >> i & 1) o[t / 8] |= 1 << (t % 8); if (p) o[t / 8] |= 1 << (t % 8); t++; } return S((char*)o, (t + 7) / 8); }
static S unpack(const S& r) { S o; for (size_t bit = 0; bit + 9 <= r.size() * 8; bit += 9) { uint8_t v = 0; for (int i = 0; i < 8; i++) if ((uint8_t)r[(bit + i) / 8] >> ((bit + i) % 8) & 1) v |= 1 << i; o += (char)v; } return o; }
static S ack() { uint8_t v = 0; for (int i = 0; i < 4; i++) v |= (((0x0A >> i) & 1) ^ c1_bit(cr, 0, false)) << i; return S(1, (char)v); }
// One frame from the reader; empty = the tag stays silent. bits = sent as raw bits with parity.
static S rx(const S& f, bool raw) {
  fill(); if (s_tag <= 0 || s_tag > 3 || f.empty()) return ""; const Tag& t = kTags[s_tag]; uint8_t c = f[0];
  if (raw) { if (s_tag != 2 || !mf) return ""; S e = unpack(f);
    if (mf == 1) { if (e.size() < 8) return ""; for (int i = 0; i < 4; i++) c1_byte(cr, e[i], true); uint32_t ar = c1_prng_successor(nt, 32); bool ok = true; for (int i = 0; i < 4; i++) { ar = c1_prng_successor(ar, 8); uint8_t p = c1_byte(cr, 0, false) ^ (uint8_t)e[4 + i]; if (p != (ar & 0xFF)) ok = false; } if (!ok) { mf = 0; return ""; } S at; for (int i = 0; i < 4; i++) { ar = c1_prng_successor(ar, 8); at += (char)(ar & 0xFF); } mf = 2; return pack(at); }
    S p; for (uint8_t b : e) p += (char)(c1_byte(cr, 0, false) ^ b); if (wrBlk >= 0) { if (p.size() >= 16) { if (wrBlk) classic.replace(wrBlk * 16, 16, p.substr(0, 16)); wrBlk = -1; return ack(); } return ""; }
    uint8_t blk = p.size() > 1 ? p[1] & 63 : 0; if ((uint8_t)p[0] == 0x30) { S d = classic.substr(blk * 16, 16); if (blk % 4 == 3) d.replace(0, 6, 6, '\0'); return pack(crcA(d)); } if ((uint8_t)p[0] == 0xA0) { wrBlk = blk; return ack(); } mf = 0; return ""; }
  if (c == 0x93 || c == 0x95) { S part = t.uid.size() == 7 ? (c == 0x93 ? S("\x88") + t.uid.substr(0, 3) : t.uid.substr(3)) : t.uid; if (t.uid.size() == 4 && c == 0x95) return ""; if (f[1] == 0x20) { uint8_t b = 0; for (uint8_t x : part) b ^= x; return part + (char)b; } bool more = t.uid.size() == 7 && c == 0x93; sel = !more; return crcA(S(1, (char)(more ? 0x04 : t.sak))); }
  if (!sel) return "";
  if (s_tag == 1) { uint8_t pg = f.size() > 1 ? f[1] : 0; if (c == 0x60) return crcA(hx("0004040201001103")); if (c == 0x30) { S d; for (int i = 0; i < 4; i++) d += ntag.substr((pg + i) % 135 * 4, 4); return crcA(d); } if (c == 0x3A && f.size() > 2) { S d; for (int i = pg; i <= (uint8_t)f[2] && i < 135; i++) d += ntag.substr(i * 4, 4); return crcA(d); } if (c == 0x39) { return crcA(S(1, (char)s_cnt) + hx("0000")); } if (c == 0x3C) { S g; for (int i = 0; i < 32; i++) g += (char)(i * 37 + 11); return crcA(g); } if (c == 0x1B) return f.substr(1, 4) == hx("FFFFFFFF") ? crcA(hx("0000")) : S(); if (c == 0xA2 && f.size() >= 6) { if (pg >= 4 && pg < 135) ntag.replace(pg * 4, 4, f.substr(2, 4)); return S(1, '\x0A'); } return ""; }
  if (s_tag == 2) { if (c == 0x60 || c == 0x61) { int blk = f[1] & 63; S k = classic.substr((blk / 4) * 64 + 48 + (c == 0x61 ? 10 : 0), 6); uint64_t key = 0; for (uint8_t x : k) key = key << 8 | x; nt = esp_random(); uint32_t cu = 0; for (int i = 0; i < 4; i++) cu = cu << 8 | (uint8_t)t.uid[i]; c1_init(cr, key); c1_word(cr, nt ^ cu, false); mf = 1; wrBlk = -1; S o; for (int i = 3; i >= 0; i--) o += (char)(nt >> (i * 8)); return o; } return ""; }
  if (c == 0xE0) { dep = true; return crcA(hx("0578807002")); } if (!dep) return ""; if ((c & 0xF0) == 0xD0) return crcA(S(1, (char)c)); if ((c & 0xF7) == 0xC2) { dep = false; return crcA(S(1, (char)c)); } if ((c & 0xE2) == 0x02) return crcA(S(1, (char)c) + apdu(f.substr(1 + ((c & 8) ? 1 : 0)))); return "";
}
static uint8_t reg[64], regB[64], hdr, irqM, irqT; static bool have, spB; static S fifo;
static void answer(const S& r) { irqM |= 0x08; if (r.empty()) irqT |= 0x40; else { fifo = r; irqM |= 0x10; } }
static void field(bool on) { if (!on) { sel = 0; dep = false; mf = 0; } }
static void cmd(uint8_t c) {
  bool isoA = (reg[3] & 0x78) == 0x08; if (c == 0xC1) memset(reg, 0, sizeof reg); if (c == 0xDB || c == 0xC2) { if (c == 0xDB) fifo.clear(); irqM = irqT = 0; }
  if (c == 0xC6 || c == 0xC7) { sel = 0; dep = false; mf = 0; wrBlk = -1; answer(isoA && s_tag > 0 && s_tag < 4 ? kTags[s_tag].atqa : S()); }
  if (c == 0xC4 || c == 0xC5) { bool raw = (reg[5] & 0xC0) == 0xC0; S f = fifo; fifo.clear(); if (!raw && c == 0xC5 && f.size() > 2 && (uint8_t)f[0] != 0x93 && (uint8_t)f[0] != 0x95) f.resize(f.size() - 2); answer(isoA ? rx(f, raw) : S()); }
}
static uint8_t xfer(uint8_t d) {
  if (!have) { have = true; hdr = d; if (d == 0xFB && !spB) { spB = true; have = false; return 0; } if (d >= 0xC0) cmd(d); return 0; }
  uint8_t a = hdr & 0x3F;
  if (hdr == 0x9F) { if (fifo.empty()) return 0; uint8_t v = fifo[0]; fifo.erase(0, 1); return v; } if (hdr == 0x80) { fifo += (char)d; return 0; } if (hdr >= 0x80) return 0;
  uint8_t* r = spB ? regB : reg; if (hdr & 0x40) { uint8_t v; if (spB) v = r[a]; else switch (a) { case 0x3F: v = 0x2A; break; case 0x1A: v = irqM; irqM = 0; break; case 0x1B: v = irqT; irqT = 0; break; case 0x1C: case 0x1D: v = 0; break; case 0x1E: v = fifo.size() & 0xFF; break; case 0x1F: v = (fifo.size() >> 8) << 6; break; case 0x31: v = 0x10; break; default: v = r[a]; } hdr = 0x40 | ((a + 1) & 0x3F); return v; }
  r[a] = d; if (!spB && a == 2) field(d & 0x08); hdr = (a + 1) & 0x3F; return 0;
}
static uint8_t begin() { have = spB = false; return 0; }
}

// ================= chip select =================
static bool sub() { return simModuleName == "Cap Sub-GHz"; } static bool isNrf() { return simModuleName.rfind("nRF24", 0) == 0; }
static int s_lr = 0; static uint8_t s_lrc[3];
extern "C" { void simPinWritten(uint8_t p, uint8_t v) { if (v) return; if (p == 5) { cc::have = false; s_lr = 0; } else if (p == 6) { nrf::have = false; nfc::begin(); } }
int simPinRead(uint8_t p) { if (p == cc::GDO0 && cc::state == 13 && !simIrqArmed(p)) return cc::level(); if (p == 39) return !(!simPins[5] || !simPins[6]); return simPins[p]; } }
uint8_t SPIClass::transfer(uint8_t d) {
  if (!simPins[6]) return isNrf() ? nrf::xfer(d) : nfc::xfer(d);
  if (!simPins[5]) { if (sub()) return cc::xfer(d); int i = s_lr++; if (i < 3) { s_lrc[i] = d; return 0x22; } return s_lrc[0] == 0x1D ? (i & 1 ? 0x14 : 0x24) : 0; }
  return 0xFF;
}

// ================= LoRa neighbours =================
void simLoraTx(float mhz, uint8_t sync, const S& d) { static uint32_t last = 0; uint32_t t = simNowUs() / 1000; if (t - last < 1200) return; last = t; char b[96]; snprintf(b, sizeof b, "LoRa packet sent on %.2f MHz, %u bytes, %s", mhz, (unsigned)d.size(), sync == 0x2B ? "Meshtastic" : sync == 0x12 ? "MeshCore" : "LoRaWAN"); simEvent("lan", b); }
static S le32(uint32_t v) { return S((char*)&v, 4); } static S vint(uint32_t v) { S o; do { o += (char)((v & 0x7F) | (v > 127 ? 0x80 : 0)); v >>= 7; } while (v); return o; } static S pb(int f, const S& v) { return vint(f << 3 | 2) + vint(v.size()) + v; } static S pv(int f, uint32_t v) { return vint(f << 3) + vint(v); }
struct Node { uint32_t id; const char *ln, *sn; uint32_t hw; float lat, lon; }; static const Node kNodes[] = {{0x7C1A40E2, "Rooftop Relay", "ROOF", 9, 48.8612f, 2.3020f}, {0x9E22B7D1, "Bike Tracker", "BIKE", 43, 48.8541f, 2.2910f}, {0x43D09A17, "Garden Node", "GRDN", 4, 48.8583f, 2.2835f}, {0xA10F55C8, "Lab Heltec", "LAB1", 43, 48.8560f, 2.2986f}, {0x5BE3017F, "T-Echo Walker", "WALK", 7, 48.8502f, 2.3065f}, {0xD477E930, "Balcony RAK", "BALC", 9, 48.8630f, 2.2941f}};
static S meshtastic(const Node& n, uint32_t port, const S& pl) {
  static const uint8_t K[16] = {0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59, 0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01}; uint32_t id = esp_random(); S d = pv(1, port) + pb(2, pl); uint8_t nn[16] = {0}, sb[16] = {0}; memcpy(nn, &id, 4); memcpy(nn + 8, &n.id, 4); size_t off = 0;
  mbedtls_aes_context a; mbedtls_aes_init(&a); mbedtls_aes_setkey_enc(&a, K, 128); mbedtls_aes_crypt_ctr(&a, d.size(), &off, nn, sb, (uint8_t*)&d[0], (uint8_t*)&d[0]); mbedtls_aes_free(&a); return le32(0xFFFFFFFF) + le32(n.id) + le32(id) + hex("63080000") + d; }
static S meshcore(int k) {
  uint32_t ts = time(nullptr); if (k % 5 != 4) { static const char* nm[] = {"Hilltop RPT", "Marta", "Harbour RPT", "Ops Room"}; static const uint8_t ty[] = {2, 1, 2, 3}; int i = k % 4; S pub; for (int j = 0; j < 32; j++) pub += (char)(i * 61 + j * 13 + 5); return hex("1100") + pub + le32(ts) + rnd(64) + (char)(0x80 | ty[i]) + nm[i]; }
  static const char* tx[] = {"Marta: anyone near the harbour?", "Hilltop: battery 87%", "Jo: copy, 3 hops", "Marta: testing the new antenna"}; static const uint8_t psk[16] = {0x8b, 0x33, 0x87, 0xe9, 0xc5, 0xcd, 0xea, 0x6a, 0xc9, 0xe5, 0xed, 0xba, 0xa1, 0x15, 0xcd, 0x72}; uint8_t sec[32] = {0}; memcpy(sec, psk, 16);
  S p = le32(ts) + S(1, '\0') + tx[k / 5 % 4]; p.resize((p.size() + 16) / 16 * 16, 0); S e(p.size(), 0); mbedtls_aes_context a; mbedtls_aes_init(&a); mbedtls_aes_setkey_enc(&a, sec, 128); for (size_t i = 0; i < p.size(); i += 16) mbedtls_aes_crypt_ecb(&a, MBEDTLS_AES_ENCRYPT, (uint8_t*)&p[i], (uint8_t*)&e[i]); mbedtls_aes_free(&a);
  auto* md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256); uint8_t h[32], m[32]; mbedtls_md(md, sec, 16, h); mbedtls_md_hmac(md, sec, 32, (uint8_t*)e.data(), e.size(), m); return hex("1500") + S((char*)h, 1) + S((char*)m, 2) + e; }
static S lorawan(int k) { static uint16_t fc[4] = {812, 45, 10233, 7}; int i = k % 4; if (k % 7 == 6) { S e = hex("00") + hex("0000D07ED5B37000") + hex("41") + S(1, (char)i) + hex("0004A30B00F1") ; e.resize(17, 0x5A); return e + rnd(6); } static const uint32_t ad[] = {0x260B1F42, 0x260B77C0, 0x0113A9E5, 0x27FC5D18}; fc[i]++; S o = S(1, (char)(i == 2 ? 0x80 : k % 9 == 8 ? 0x60 : 0x40)) + le32(ad[i]) + S(1, (char)0x80) + S((char*)&fc[i], 2) + S(1, (char)(i + 1)); return o + rnd(8 + i * 5) + rnd(4); }
static void lora() {
  SX1262* r = simLora(); if (!r || !r->rx || !r->isr) return; static int k = 0; S p; k++;
  if (r->sync == 0x2B) { const Node& n = kNodes[k / 2 % 6]; if (k % 9 == 8) p = meshtastic(n, 1, "Hello from the simulator"); else if (k & 1) { int32_t la = n.lat * 1e7f, lo = n.lon * 1e7f; p = meshtastic(n, 3, S("\x0D") + le32(la) + "\x15" + le32(lo) + pv(3, 42) + "\x25" + le32(time(nullptr))); } else { char id[12]; snprintf(id, sizeof id, "!%08x", (unsigned)n.id); p = meshtastic(n, 4, pb(1, id) + pb(2, n.ln) + pb(3, n.sn) + pb(4, S("\x02\x11", 2) + le32(n.id)) + pv(5, n.hw) + pb(8, S(32, (char)(n.id >> 5)))); } }
  else p = r->sync == 0x12 ? meshcore(k) : lorawan(k);
  r->simRx(std::vector<uint8_t>(p.begin(), p.end()), -62 - (int)(esp_random() % 50), 9.5f - (int)(esp_random() % 14));
}
void simChipsBegin() { simPins[5] = simPins[6] = simPins[12] = simPins[13] = 1; simEvery(2800, cc::remotes); simEvery(1100, lora); }
