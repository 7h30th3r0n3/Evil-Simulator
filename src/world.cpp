// Invented WiFi neighbourhood and LAN. Names, addresses and secrets are fictional.
#include "ble.h"
#include "net.h"
#include "rt.h"
#include <WiFi.h>
#include <WiFiUdp.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>
#include <map>

static SimAp ap(const char* s, const char* mac, uint8_t ch, int rssi, wifi_auth_mode_t a, const char* pass = nullptr) { SimAp x; x.ssid = s; memcpy(x.bssid, hex(mac).data(), 6); x.ch = ch; x.rssi = rssi; x.auth = a; x.pass = pass; return x; }
std::vector<SimAp> simAps = {
  ap("Evil-Lab", "E4AABC120001", 6, -38, WIFI_AUTH_WPA2_PSK, "password123"), ap("CoffeeLab Guest", "50C7BF3A1102", 1, -51, WIFI_AUTH_OPEN),
  ap("HomeNet-4F2A", "A0F3C1884F2A", 1, -57, WIFI_AUTH_WPA2_PSK, "sunshine"), ap("SmartOffice", "2C3AFDC20B71", 11, -60, WIFI_AUTH_WPA2_WPA3_PSK, "letmein123"),
  ap("IoT-Garden", "001E2A6D9031", 6, -62, WIFI_AUTH_WEP, "GARDN"), ap("Corp-Secure", "A8469D07E411", 11, -64, WIFI_AUTH_WPA2_ENTERPRISE), ap("Printer-Setup-88", "9CB6D04E8810", 6, -66, WIFI_AUTH_OPEN),
  ap("Box-7C31", "F4CAE5907C31", 3, -69, WIFI_AUTH_WPA_WPA2_PSK, "wps"), ap("", "A0F3C1884F2B", 1, -70, WIFI_AUTH_WPA2_PSK, "sunshine"), ap("FreeTransit WiFi", "00259C4471A0", 9, -73, WIFI_AUTH_OPEN),
  ap("Fiber-Neo-5D", "38D5472E905D", 11, -75, WIFI_AUTH_WPA3_PSK), ap("TV-LivingRoom", "B8D50B63F219", 4, -78, WIFI_AUTH_WPA2_PSK, "wps"), ap("Garage37", "30B5C2A81E37", 13, -81, WIFI_AUTH_WPA2_PSK, "iloveyou"), ap("Neighbor_2G", "C46E1F29D08A", 8, -84, WIFI_AUTH_WPA_PSK, "qwertyuiop"),
  ap("ardrone2_SIM042", "9003B70A4C42", 10, -71, WIFI_AUTH_OPEN), ap("CSI-Beacon-01", "24DCC3A10B00", 11, -48, WIFI_AUTH_OPEN)};

struct Sta { uint8_t mac[6]; int ap; int rssi; }; static std::vector<Sta> s_stas; static const char* kProbes[] = {"Airport Lounge", "Hotel Aurora", "HomeNet-4F2A", "CoffeeLab Guest", "Grandma WiFi", "ConferenceHall", "TrainWiFi", "Beach Bar"};
void simAir(const std::string& f, int rssi); bool simPromOn();
static std::string m6(const uint8_t* m) { return std::string((const char*)m, 6); } static const std::string BC(6, (char)0xFF);
static std::string seqc() { static uint16_t s = 0; s += 16; return {(char)(s & 0xF0), (char)(s >> 8)}; }
static std::string ie(uint8_t t, const std::string& d) { std::string o; o += (char)t; o += (char)d.size(); return o + d; }
static std::string bodyIes(const SimAp& a) {
  std::string o = ie(0, a.ssid) + ie(1, hex("82848B960C121824")) + ie(3, std::string(1, (char)a.ch)) + ie(5, hex("00010000"));
  auto rsn = [&](const char* akm, const char* caps) { o += ie(0x30, hex("0100 000FAC04 0100 000FAC04") + hex(akm) + hex(caps)); };
  switch (a.auth) { case WIFI_AUTH_WPA2_PSK: rsn("0100 000FAC02", "0000"); break; case WIFI_AUTH_WPA_WPA2_PSK: rsn("0100 000FAC02", "0000"); o += ie(0xDD, hex("0050F201 0100 0050F202 0100 0050F202 0100 0050F202")); break; case WIFI_AUTH_WPA_PSK: o += ie(0xDD, hex("0050F201 0100 0050F202 0100 0050F202 0100 0050F202")); break; case WIFI_AUTH_WPA2_WPA3_PSK: rsn("0200 000FAC02 000FAC08", "8000"); break; case WIFI_AUTH_WPA3_PSK: rsn("0100 000FAC08", "C000"); break; case WIFI_AUTH_WPA2_ENTERPRISE: rsn("0100 000FAC01", "0000"); break; default: break; }
  if (a.pass && !strcmp(a.pass, "wps")) o += ie(0xDD, hex("0050F204 104A0001 10 1044000102 1041000100 103B000103 1021 0008") + "DemoCorp" + hex("1023 0005") + "BoxV5" + hex("1011 0006") + "HomeAP" + hex("1008 0002 0086"));
  return o;
}
static std::string beacon(const SimAp& a, uint8_t fc = 0x80, const std::string& to = BC) { std::string f; f += (char)fc; f += '\0'; f += std::string(2, '\0'); f += to + m6(a.bssid) + m6(a.bssid) + seqc(); uint64_t ts = simNowUs(); f += std::string((char*)&ts, 8); f += hex("6400"); f += hex(a.auth == WIFI_AUTH_OPEN ? "2104" : "3104"); return f + bodyIes(a); }

// ---- WPA2 four-way handshake with a correct MIC, so the cracker really finds the password ----
static std::string hmacSha1(const std::string& k, const std::string& d) { uint8_t o[20]; mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA1), (const uint8_t*)k.data(), k.size(), (const uint8_t*)d.data(), d.size(), o); return std::string((char*)o, 20); }
static std::string rnd(size_t n) { std::string s(n, 0); esp_fill_random(&s[0], n); return s; }
static std::string pmkOf(const SimAp& a) { static std::map<std::string, std::string> c; auto& v = c[a.ssid]; if (v.empty()) { uint8_t o[32]; mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA1, (const uint8_t*)a.pass, strlen(a.pass), (const uint8_t*)a.ssid, strlen(a.ssid), 4096, 32, o); v.assign((char*)o, 32); } return v; }
static std::string dataHdr(bool toAp, const Sta& s, const SimAp& a, bool prot, bool qos = true) { std::string f; f += (char)(qos ? 0x88 : 0x08); f += (char)((toAp ? 1 : 2) | (prot ? 0x40 : 0)); f += hex("3A01"); f += toAp ? m6(a.bssid) + m6(s.mac) + m6(a.bssid) : m6(s.mac) + m6(a.bssid) + m6(a.bssid); f += seqc(); if (qos) f += std::string(2, '\0'); return f; }
static std::string eapolKey(uint16_t info, uint8_t replay, const std::string& nonce, const std::string& kd, const std::string& kck) {
  std::string b = hex("02"); b += (char)(info >> 8); b += (char)info; b += hex("0010"); b += std::string(7, '\0') + (char)replay; b += nonce + std::string(16 + 8 + 8, '\0') + std::string(16, '\0'); b += (char)(kd.size() >> 8); b += (char)kd.size(); b += kd;
  std::string p = hex("0203"); p += (char)(b.size() >> 8); p += (char)b.size(); p += b; if (!kck.empty()) p.replace(81, 16, hmacSha1(kck, p).substr(0, 16)); return p;
}
static const std::string LLC = hex("AAAA03000000888E");
int simStaCount() { return s_stas.size(); }
// First entry holds the channel, then beacon and M1..M4 in order; the auth/assoc pair is only sent live.
static std::vector<std::pair<std::string, int>> hsFrames(int si) {
  const Sta s = s_stas[si]; const SimAp a = simAps[s.ap]; if (!a.pass || strlen(a.pass) < 8 || !(a.auth == WIFI_AUTH_WPA2_PSK || a.auth == WIFI_AUTH_WPA_WPA2_PSK || a.auth == WIFI_AUTH_WPA2_WPA3_PSK)) return {};
  std::string an = rnd(32), sn = rnd(32), am = m6(a.bssid), sm = m6(s.mac), data = std::min(am, sm) + std::max(am, sm) + std::min(an, sn) + std::max(an, sn), pmk = pmkOf(a), ptk;
  for (char i = 0; i < 3; i++) ptk += hmacSha1(pmk, std::string("Pairwise key expansion") + '\0' + data + i); std::string kck = ptk.substr(0, 16), rsn = hex("30140100000FAC040100000FAC040100000FAC020000");
  std::string pmkid = hmacSha1(pmk, "PMK Name" + am + sm).substr(0, 16);
  std::string m1 = dataHdr(false, s, a, false) + LLC + eapolKey(0x008A, 1, an, hex("DD14000FAC04") + pmkid, ""), m2 = dataHdr(true, s, a, false) + LLC + eapolKey(0x010A, 1, sn, rsn, kck), m3 = dataHdr(false, s, a, false) + LLC + eapolKey(0x13CA, 2, an, rnd(56), kck), m4 = dataHdr(true, s, a, false) + LLC + eapolKey(0x030A, 2, std::string(32, '\0'), "", kck);
  std::string auth; auth += (char)0xB0; auth += '\0'; auth += hex("3A01") + am + sm + am + seqc() + hex("0000 0100 0000"); std::string asc; asc += '\0'; asc += '\0'; asc += hex("3A01") + am + sm + am + seqc() + hex("3104 0A00") + ie(0, a.ssid) + ie(1, hex("82848B96")) + rsn;
  int r = s.rssi; return {{auth, r}, {asc, r}, {beacon(a), a.rssi}, {m1, a.rssi}, {m2, r}, {m3, a.rssi}, {m4, r}};
}
static void handshake(int si) { uint8_t ch = simAps[s_stas[si].ap].ch; uint32_t ms = 0; for (auto& f : hsFrames(si)) { simAfter(ms, [=] { if (simChannel() == ch) simAir(f.first, f.second); }); ms += 8; } }
std::vector<std::string> simHandshakeFrames(int si) { auto v = hsFrames(si); if (v.empty()) return {}; std::vector<std::string> o = {std::string(1, (char)simAps[s_stas[si].ap].ch)}; for (size_t i = 2; i < v.size(); i++) o.push_back(v[i].first); return o; }
static std::map<int, uint64_t> s_reconn;
static void kicked(int si) { if (simNowUs() < s_reconn[si]) return; s_reconn[si] = simNowUs() + 4000000; simAfter(700 + esp_random() % 900, [si] { handshake(si); }); }
static uint32_t s_txCount = 0; static std::map<std::string, uint32_t> s_seen;
void simExtraTx(const uint8_t* f, int n);   // world_air.cpp
void simWifiTx(const uint8_t* f, int n) {
  simExtraTx(f, n);
  s_txCount++; uint8_t fc = f[0];
  if (n >= 24 && (fc == 0xC0 || fc == 0xA0)) { bool all = !memcmp(f + 4, BC.data(), 6); for (size_t i = 0; i < s_stas.size(); i++) { auto& a = simAps[s_stas[i].ap]; if (memcmp(f + 16, a.bssid, 6) && memcmp(f + 10, a.bssid, 6)) continue; if (a.auth == WIFI_AUTH_WPA3_PSK) continue; if (all || !memcmp(f + 4, s_stas[i].mac, 6) || !memcmp(f + 10, s_stas[i].mac, 6)) kicked(i); } static uint64_t last = 0; if (simNowUs() - last > 200000) { last = simNowUs(); simEvent("deauth", ""); } }
  if (n > 40 && fc == 0x80 && f[36] == 0 && f[37] <= 32 && 38 + f[37] <= n) { std::string s((const char*)f + 38, f[37]); uint32_t now = simNowUs() / 1000; auto& t = s_seen[s]; if (!t || now - t > 3000) { t = now; if (s_seen.size() > 300) s_seen.clear(); simEvent("beacon", s.c_str()); } }
}
void simExtraAir(uint32_t now);   // world_air.cpp: enterprise logins, drones, WEP traffic, CSI...
void simPromTick() {
  if (!simPromOn()) return; uint8_t ch = simChannel(); uint32_t now = simNowUs() / 1000; static uint32_t nb[32], nd[32], np = 0;
  for (size_t i = 0; i < simAps.size(); i++) if (simAps[i].ch == ch && now >= nb[i]) { nb[i] = now + 102; simAir(beacon(simAps[i]), simAps[i].rssi + (int)(esp_random() % 5) - 2); }
  for (size_t i = 0; i < s_stas.size(); i++) { auto& s = s_stas[i]; auto& a = simAps[s.ap]; if (a.ch != ch || now < nd[i] || a.auth == WIFI_AUTH_WEP) continue; nd[i] = now + 40 + esp_random() % 260; bool up = esp_random() & 1, enc = a.auth != WIFI_AUTH_OPEN; simAir(dataHdr(up, s, a, enc) + (enc ? hex("2B9C002000000000") : hex("AAAA0300000008004500")) + rnd(40 + esp_random() % 400), up ? s.rssi + (int)(esp_random() % 5) - 2 : a.rssi); }
  if (now >= np) { np = now + 500 + esp_random() % 900; uint8_t mac[6]; uint32_t k = esp_random() % 8; esp_fill_random(mac, 6); static const uint8_t pm[4][6] = {{0x5E, 0x2A, 0x71, 0x0C, 0x44, 0x91}, {0xA6, 0x18, 0x3F, 0x90, 0x2D, 0x07}, {0xF8, 0x4D, 0x89, 0x31, 0x7C, 0x20}, {0x40, 0xA1, 0x08, 0x52, 0xBE, 0x63}}; memcpy(mac, pm[k & 3], 6); std::string f; f += '\x40'; f += '\0'; f += hex("0000") + BC + m6(mac) + BC + seqc() + ie(0, esp_random() % 5 ? kProbes[k] : "") + ie(1, hex("82848B960C121824")) + ie(0x32, hex("3048606C")) + ie(0x2D, hex("EF1917FFFF000000000000000000000000000000000000000000")); simAir(f, -45 - (int)(esp_random() % 40)); }
  simExtraAir(now);
}

// ================= LAN =================
static SimHost host(uint8_t l, const char* mac, const char* n, std::vector<uint16_t> p) { SimHost h; h.last = l; memcpy(h.mac, hex(mac).data(), 6); h.name = n; h.ports = std::move(p); return h; }
std::vector<SimHost> simHosts = {
  host(1, "E4AABC120000", "GATEWAY", {53, 80, 443, 1900, 5000}), host(10, "0011324C7A10", "NAS-LAB", {21, 22, 80, 139, 445, 5000}), host(12, "3C2AF46E0D12", "PRINTER-2F", {80, 443, 515, 631, 9100}), host(20, "000C29A1D020", "DC01", {53, 88, 135, 139, 389, 445, 636, 3389, 5985}), host(25, "4419B6D30C25", "CAM-FRONT", {80, 554, 8000}),
  host(26, "BCAD28F70126", "CAM-GARAGE", {80, 554, 8080}), host(30, "00155D3B7A30", "DESKTOP-WIN11", {135, 139, 445, 3389, 5985}), host(35, "6CADF8A41735", "TV-SALON", {8008, 8009, 8443, 9000}), host(36, "B0A7373C5E36", "ROKU-BEDROOM", {8060}), host(40, "00156D7F9240", "PBX", {22, 80, 5060, 5061}), host(50, "DCA632881A50", "RASPBERRYPI", {22, 23, 80, 1883, 8080}), host(77, "7C9EBD45F077", "ESP-SENSOR", {80})};
SimHost* simHostAt(IPAddress ip) { for (auto& h : simHosts) if (h.last == ip[3] && ip[0] == 192 && ip[1] == 168 && ip[2] == 1) return &h; return nullptr; }
bool simNameLookup(const char* h, IPAddress& ip) {
  std::string n = h; for (auto& c : n) c = tolower(c); if (n.size() > 6 && n.substr(n.size() - 6) == ".local") n = n.substr(0, n.size() - 6);
  for (auto& x : simHosts) { std::string m = x.name; for (auto& c : m) c = tolower(c); if (m == n) { ip = IPAddress(192, 168, 1, x.last); return true; } }
  if (n.find('.') == std::string::npos) return false; uint32_t k = 2166136261u; for (char c : n) k = (k ^ c) * 16777619u; ip = IPAddress(203, 0, 113, 1 + k % 250); return true;   // TEST-NET-3: documentation range
}

void simServices(SimConn& c, SimHost* h);   // world_net.cpp
void simService(SimConn& c) {
  if (c.rport == 5556 && WiFi.SSID().startsWith("ardrone")) { c.onData = [](SimConn& c) { if (c.in.find("290717696") != std::string::npos) { static uint64_t t = 0; if (simNowUs() - t > 5000000) simEvent("lan", "The toy drone cuts its motors and lands"); t = simNowUs(); } c.in.clear(); }; return; }
  simServices(c, simHostAt(c.rip)); }
void simBleWorld(); void simVictims(); void simPeersBegin(); void simKeysBegin();
void simWorldBegin() {
  auto st = [](const char* m, int a, int r) { Sta s; memcpy(s.mac, hex(m).data(), 6); s.ap = a; s.rssi = r; s_stas.push_back(s); };
  st("F84D8931AA10", 0, -44); st("40A108526B21", 0, -52); st("DCA632881A50", 0, -57); st("5E2A710C4491", 1, -59); st("A6183F902D07", 1, -63); st("B827EB4419C3", 2, -61); st("3C5AB48E7102", 2, -68); st("9C305B12E8D4", 3, -66); st("001A2B77C0D1", 4, -64); st("7085C2F03B59", 5, -67); st("ACBC32994E08", 7, -72); st("E0B9A53D1764", 11, -79); st("2CF05D8831BE", 12, -83);
  simEvery(5, simPromTick); simEvery(500, simVictims); simEvery(20000, [] { if (simPromOn()) { size_t i = esp_random() % s_stas.size(); kicked(i); } }); simBleWorld(); simPeersBegin(); simKeysBegin();
}
