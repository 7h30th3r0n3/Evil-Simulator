// Rarer frames on the air: WEP traffic, EAP identities, drones, a Pwnagotchi and channel state. All of it is invented.
#include "ble.h"
#include "net.h"
#include "rt.h"
#include <WiFi.h>
#include <esp_random.h>
#include <cmath>
#include <cstring>
#include <string>

void simAir(const std::string& f, int rssi); bool simCsiOn(); void simCsi(const uint8_t mac[6], int8_t* iq, int n, int rssi); bool simEspNowOn();
extern std::string simModuleName;
static std::string m6(const uint8_t* m) { return std::string((const char*)m, 6); }
static const std::string BC(6, (char)0xFF);
static std::string seqc() { static uint16_t s = 0; s += 16; return {(char)(s & 0xF0), (char)(s >> 8)}; }
static std::string ie(uint8_t t, const std::string& d) { std::string o; o += (char)t; o += (char)d.size(); return o + d; }
static std::string hdr(const char* fc, const std::string& a1, const std::string& a2, const std::string& a3) { return hex(fc) + hex("3A01") + a1 + a2 + a3 + seqc(); }
static void later(uint32_t ms, uint8_t ch, const std::string& f, int rssi) { simAfter(ms, [=] { if (simChannel() == ch) simAir(f, rssi); }); }

// ---- WEP: real RC4 with the real key, so the PTW attack has to work for its result ----
static const SimAp* wepAp() { for (auto& a : simAps) if (a.auth == WIFI_AUTH_WEP) return &a; return nullptr; }
static const uint8_t kWepSta[6] = {0x00, 0x1A, 0x2B, 0x77, 0xC0, 0xD1};
static std::string wepSeal(const std::string& key, const std::string& plain) {
  static uint32_t iv = esp_random() & 0xFFFFFF; iv = (iv + 1) & 0xFFFFFF;
  std::string k = {(char)iv, (char)(iv >> 8), (char)(iv >> 16)}, out = k + '\0', d = plain; k += key;
  uint32_t c = ~0u; for (uint8_t b : d) { c ^= b; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } c = ~c; d += std::string((char*)&c, 4);
  uint8_t S[256]; for (int i = 0; i < 256; i++) S[i] = i;
  for (int i = 0, j = 0; i < 256; i++) { j = (j + S[i] + (uint8_t)k[i % k.size()]) & 255; std::swap(S[i], S[j]); }
  int a = 0, b = 0; for (char& x : d) { a = (a + 1) & 255; b = (b + S[a]) & 255; std::swap(S[a], S[b]); x ^= S[(S[a] + S[b]) & 255]; }
  return out + d;
}
static std::string wepArp(bool reply) { return hex(reply ? "AAAA030000000806 0001080006040002 001A2B77C0D1 C0A80137 001A2B77C0D2 C0A80101" : "AAAA030000000806 0001080006040001 001A2B77C0D1 C0A80137 000000000000 C0A80101"); }
static void wepAir(uint32_t now) {
  static uint32_t arp = 0, data = 0; const SimAp* a = wepAp(); if (!a || simChannel() != a->ch) return; std::string b = m6(a->bssid), s = m6(kWepSta);
  if (now >= arp) { arp = now + 1500 + esp_random() % 2500; simAir(hdr("0841", b, s, BC) + wepSeal(a->pass, wepArp(false)), -64); simAir(hdr("0842", BC, b, s) + wepSeal(a->pass, wepArp(false)), a->rssi); }
  if (now >= data) { data = now + 60 + esp_random() % 200; std::string p = hex("AAAA030000000800 4500") + std::string(30 + esp_random() % 300, 'x'); simAir(hdr("0841", b, s, b) + wepSeal(a->pass, p), -64); }
}
static void wepTx(const uint8_t* f, int n, const SimAp& a) {
  std::string b = m6(a.bssid), me((const char*)f + 10, 6);
  if (f[0] == 0xB0 && n >= 30 && f[26] == 1) later(6, a.ch, hdr("B000", me, b, b) + hex("0000 0200 0000"), a.rssi);
  else if (f[0] == 0x00 && n >= 28) later(6, a.ch, hdr("1000", me, b, b) + hex("1100 0000 01C0") + ie(1, hex("82848B96")), a.rssi);
  else if ((f[0] & 0x0C) == 0x08 && f[1] & 0x40) {   // replayed ARP: the AP relays it and the target answers, each under a fresh IV
    simAir(hdr("0842", BC, b, m6(kWepSta)) + wepSeal(a.pass, wepArp(false)), a.rssi); simAir(hdr("0842", m6(kWepSta), b, b) + wepSeal(a.pass, wepArp(true)), a.rssi);
  }
}

// ---- EAP-SIM identities. MCC 001 / MNC 01 is the network code reserved for tests: no real subscriber has it ----
static std::string eapIdentity(const std::string& ap, const std::string& sta, int k) {
  char id[64]; snprintf(id, sizeof id, "00010100000001%02d@wlan.mnc001.mcc001.3gppnetwork.org", k); std::string i = id, e = hex("02 01"); uint16_t n = 5 + i.size(); e += (char)(n >> 8); e += (char)n; e += '\x01'; e += i;
  std::string p = hex("0100"); p += (char)(n >> 8); p += (char)n; return hdr("0801", ap, sta, ap) + hex("AAAA03000000888E") + p + e;
}
static std::string phoneMac(int k) { std::string m = hex("021A7C40E100"); m[5] = (char)(0x10 + k); return m; }
static void imsiAir(uint32_t now) {
  static uint32_t t = 0; uint8_t ch = simChannel(); if (now < t || (ch != 1 && ch != 6 && ch != 11)) return; t = now + 3500 + esp_random() % 6000; int k = esp_random() % 7; simAir(eapIdentity(hex("021500FACE01"), phoneMac(k), k), -48 - k * 4);
}
static void imsiTx(const uint8_t* f, int n) {   // a phone that knows the SSID walks through probe, auth, association and identity
  static uint64_t busy = 0; static int k = 7; if (simModuleName != "IMSI Catcher" || n < 24) return; std::string me((const char*)f + 10, 6), sta = phoneMac(k); uint8_t ch = simChannel(); bool forUs = !memcmp(f + 4, sta.data(), 6);
  if (f[0] == 0x80 && simNowUs() > busy) { busy = simNowUs() + 6000000; if (++k > 14) k = 7; sta = phoneMac(k); later(400, ch, hdr("4000", BC, sta, BC) + ie(0, std::string((const char*)f + 38, f[37])) + ie(1, hex("82848B96")), -50); }
  else if (f[0] == 0x50 && forUs) later(60, ch, hdr("B000", me, sta, me) + hex("0000 0100 0000"), -50);
  else if (f[0] == 0xB0 && forUs) later(60, ch, hdr("0000", me, sta, me) + hex("3104 0A00") + ie(0, "FreeWifi_secure"), -50);
  else if (f[0] == 0x08 && forUs) later(60, ch, eapIdentity(me, sta, k), -50);
}

// ---- Remote ID drones and a Pwnagotchi ----
static std::string le32(int32_t v) { return std::string((char*)&v, 4); }
static std::string beaconHead(const std::string& mac) { return hdr("8000", BC, mac, mac) + std::string(8, '\0') + hex("6400 2104"); }
static void droneAir(uint32_t now) {
  static uint32_t t = 0; if (simChannel() != 6 || now < t) return; t = now + 450; double a = simNowUs() / 1e6 / 40;
  auto drone = [&](const char* mac, const char* sn, double r, int rssi) {
    std::string id = hex("02 12") + std::string(sn, 20) + std::string(3, '\0'), loc = hex("12 20 5A 14 00") + le32((48.8562 + r * sin(a)) * 1e7) + le32((2.2979 + r * cos(a)) * 1e7) + hex("C409 C409 D007 4A 33 0A00 01 00"); loc.resize(25);
    simAir(beaconHead(hex(mac)) + ie(0, std::string("RID-") + std::string(sn + 12, 8)) + ie(0xDD, hex("FA0BBC0D 01 F2 19 02") + id + loc), rssi);
  };
  drone("60601F5A1C07", "1581F5SIM00WIFI00001", 0.0012, -58); if (esp_random() & 1) drone("90033D21B8E4", "1748SIMDEMO0WIFI0002", 0.0021, -77);
}
static void pwnaAir(uint32_t now) {
  static uint32_t t = 0; if (now < t) return; t = now + 3000 + esp_random() % 2500; bool b = esp_random() % 3 == 0; char j[300];
  snprintf(j, sizeof j, "{\"epoch\":%u,\"face\":\"%s\",\"identity\":\"%064x\",\"name\":\"%s\",\"policy\":{},\"pwnd_run\":%d,\"pwnd_tot\":%d,\"session_id\":\"00:00:00:00:00:00\",\"uptime\":%u,\"version\":\"1.5.5\"}", now / 60000 + 12, b ? "(-__-)" : "(^__^)", b ? 0xb0b : 0xace, b ? "sleepy" : "simgotchi", b ? 1 : 4, b ? 17 : 128, now / 1000);
  std::string s = j, f = beaconHead(hex("DEADBEEFDEAD")); for (size_t i = 0; i < s.size(); i += 255) f += ie(0xDE, s.substr(i, 255)); simAir(f, b ? -74 : -55);
}

// ---- Channel state: a quiet room, somebody breathing, and somebody walking through it now and then ----
static void csi() {
  if (!simCsiOn()) return; static uint64_t t0 = 0, seen = 0; if (simNowUs() - seen > 1000000) t0 = simNowUs(); seen = simNowUs(); double t = simNowUs() / 1e6, ph = fmod((simNowUs() - t0) / 1e6, 24); bool walk = ph > 13 && ph < 20; static uint8_t turn = 0; uint8_t mac[6]; int8_t iq[128];
  if (simEspNowOn()) memcpy(mac, hex(turn++ & 1 ? "24DCC3A10B01" : "24DCC3A10B02").data(), 6); else { std::string b = WiFi.BSSIDstr().c_str(); if (sscanf(b.c_str(), "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", mac, mac + 1, mac + 2, mac + 3, mac + 4, mac + 5) != 6) return; }
  for (int i = 0; i < 64; i++) { double g = 34 + 9 * sin(i * 0.23) + 1.6 * sin(t * 1.55 + i * 0.09) + (int)(esp_random() % 3) - 1; if (walk) g += 20 * sin(t * 13 + i * 0.37) * sin(t * 2.9 + i * 0.11); double p = i * 0.4 + t; iq[i * 2] = (int8_t)(g * sin(p)); iq[i * 2 + 1] = (int8_t)(g * cos(p)); }
  simCsi(mac, iq, sizeof iq, -48);
}
void simExtraAir(uint32_t now) { wepAir(now); imsiAir(now); droneAir(now); pwnaAir(now); }
void simExtraTx(const uint8_t* f, int n) { const SimAp* w = wepAp(); if (w && n >= 24 && !memcmp(f + 4, w->bssid, 6)) wepTx(f, n, *w); imsiTx(f, n); }
void simAirBegin() { simEvery(10, csi); }
