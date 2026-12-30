// Devices on the other end of the wires and of ESP-NOW: GNSS receiver, ESP32-C5, a router console, mesh friends, sniffer boards.
#include "ble.h"
#include "net.h"
#include "rt.h"
#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <esp_random.h>
#include <cmath>
#include <cstring>
extern std::string simModuleName; void simEspNowRx(const uint8_t from[6], const std::string& d, int rssi); bool simEspNowOn();
std::vector<std::string> simHandshakeFrames(int si); int simStaCount();
static void line(const std::string& l, uint32_t ms = 5) { simAfter(ms, [l] { if (Serial1.simOpen()) { std::string b = l + "\r\n"; Serial1.simFeed((const uint8_t*)b.data(), b.size()); } }); }

// ---- ESP32-C5 slave ----
static struct { bool run = true, deauth = false, ward = false, sniff = false, led = true; std::string band = "ALL", target = "(none)", chans; uint32_t interval = 4000, history = 30000; bool all = false; } C5;
struct Ap5 { const char* ssid; const char* mac; int ch; int rssi; const char* auth; };
static const Ap5 kAp5[] = {{"Evil-Lab-5G", "E4:AA:BC:12:00:02", 36, -44, "WPA2"}, {"HomeNet-4F2A_5G", "A0:F3:C1:88:4F:2C", 44, -61, "WPA2"}, {"SmartOffice", "2C:3A:FD:C2:0B:72", 100, -66, "WPA2/WPA3"}, {"Corp-Secure", "A8:46:9D:07:E4:12", 52, -70, "WPA2-ENT"}, {"Fiber-Neo-5D", "38:D5:47:2E:90:5E", 149, -78, "WPA3"}};
static std::vector<std::string> c5Aps() {   // "ch | rssi | auth | bssid | ssid"
  std::vector<std::string> v; char b[120];
  if (C5.band != "5G") for (auto& a : simAps) { const uint8_t* m = a.bssid; const char* s = a.auth == WIFI_AUTH_OPEN ? "OPEN" : a.auth == WIFI_AUTH_WEP ? "WEP" : a.auth == WIFI_AUTH_WPA3_PSK ? "WPA3" : a.auth == WIFI_AUTH_WPA2_ENTERPRISE ? "WPA2-ENT" : "WPA2"; snprintf(b, sizeof b, "%d | %d | %s | %02X:%02X:%02X:%02X:%02X:%02X | %s", a.ch, a.rssi, s, m[0], m[1], m[2], m[3], m[4], m[5], a.ssid); v.push_back(b); }
  if (C5.band != "2G") for (auto& a : kAp5) { snprintf(b, sizeof b, "%d | %d | %s | %s | %s", a.ch, a.rssi, a.auth, a.mac, a.ssid); v.push_back(b); }
  return v;
}
static void c5List(uint32_t at) { line("idx | ch | rssi | auth | bssid | ssid", at); int i = 0; for (auto& l : c5Aps()) line(std::to_string(i++) + " | " + l, at += 12); }
static void c5Info() {
  auto o = [](bool b) { return b ? "ON" : "OFF"; }; uint32_t t = 4; for (std::string l : {std::string("=== Config ==="), std::string("scanRunning: ") + o(C5.run), std::string("deauthEnabled: ") + o(C5.deauth), std::string("wardEnabled: ") + o(C5.ward), std::string("sniffEnabled: ") + o(C5.sniff), std::string("ledEnabled: ") + o(C5.led), "bandMode: " + C5.band, "scanInterval(ms): " + std::to_string(C5.interval), "historyReset(ms): " + std::to_string(C5.history), "Target: " + C5.target, std::string("================")}) line(l, t += 4);
}
static void c5Cmd(std::string c) {
  auto is = [&](const char* p) { return c.rfind(p, 0) == 0; }; auto on = [&] { return c.size() > 2 && c.substr(c.size() - 2) == "ON"; };
  if (c == "START") { C5.run = true; line("Scan START"); } else if (c == "STOP") { C5.run = false; line("Scan STOP"); }
  else if (c == "HELP") { uint32_t t = 2; for (const char* l : {"HELP", "START | STOP", "SCAN | SCAN ALL", "LIST", "BAND ALL|2G|5G", "DEAUTH ON|OFF", "WARD ON|OFF", "SNIFF ON|OFF", "TARGET SSID <name>", "TARGET BSSID <mac>", "TARGET INDEX <n,m-o>", "TARGET CLEAR", "CHAN SET|ADD|CLEAR|RESET", "INTERVAL <ms>", "HISTORY <ms>", "INFO | CONFIG"}) line(l, t += 4); }
  else if (is("SCAN")) { line(c == "SCAN ALL" ? "Reference scan (SCAN ALL)" : "Manual scan requested."); c5List(1800); } else if (c == "LIST") c5List(10); else if (c == "INFO" || c == "CONFIG") c5Info();
  else if (is("BAND ")) { C5.band = c.substr(5); line("Band: " + C5.band); } else if (is("DEAUTH")) { C5.deauth = on(); if (on()) C5.ward = false; line(std::string("Deauth: ") + (on() ? "ON" : "OFF")); }
  else if (is("WARD HISTORY")) line("Ward history updated."); else if (is("WARD")) { C5.ward = on(); if (on()) C5.deauth = C5.sniff = false; line(std::string("Ward: ") + (on() ? "ON" : "OFF")); }
  else if (is("SNIFF_TIMEOUT")) line("Sniff timeout updated."); else if (is("SNIFF")) { C5.sniff = on(); if (on()) C5.ward = false; line(std::string("Sniff: ") + (on() ? "ON" : "OFF")); } else if (is("LED")) { C5.led = on(); line(std::string("LED: ") + (on() ? "ON" : "OFF")); }
  else if (c == "TARGET CLEAR") { C5.target = "(none)"; line("Targets cleared."); } else if (is("TARGET ")) { C5.target = c.substr(7); line("Target " + C5.target); }
  else if (c == "CHAN LIST") line("Channels: 1,2,3,4,5,6,7,8,9,10,11,12,13,36,40,44,48,52,100,149"); else if (is("CHAN")) line("Channels updated."); else if (is("INTERVAL ")) { C5.interval = atoi(c.c_str() + 9); line("scanInterval updated."); } else if (is("HISTORY ")) { C5.history = atoi(c.c_str() + 8); line("historyReset updated."); }
  else if (c == "FACTORY") { C5 = {}; line("Defaults restored."); } else if (!c.empty()) line("Unknown command. Type HELP.");
}
static void c5Air() {
  if (!C5.run || simModuleName != "ESP32C5 Serial" || !Serial1.simOpen()) return; auto v = c5Aps(); if (v.empty()) return; const std::string a = v[esp_random() % v.size()]; size_t p = a.find(" | "); std::string ch = a.substr(0, p), ssid = a.substr(a.rfind(" | ") + 3); if (ssid.empty()) ssid = "(hidden)";
  if (C5.ward) line("WARD|ap_ch=" + ch + "|ssid=" + ssid); else if (C5.sniff) line("EAPOL ch" + ch + " " + ssid); else if (C5.deauth) line("Deauth ch" + ch + " " + ssid); else line("Scanning channel: " + ch);
}

// ---- Router console on the UART Shell pads: 115200 8N1 ----
static bool s_sh = false; static uint64_t s_shAt = 0;
static void prompt(uint32_t ms) { simAfter(ms, [] { if (Serial1.simOpen()) Serial1.simFeed((const uint8_t*)"root@SimRouter:~# ", 18); }); }
static void shell(const std::string& c) {
  auto say = [](std::initializer_list<const char*> l) { uint32_t t = 4; for (auto s : l) line(s, t += 3); prompt(t + 4); };
  if (c.empty()) prompt(3); else if (c == "help") say({"Built-in commands:", " cat cd echo exit free id ls ps reboot uname uptime"}); else if (c == "id") say({"uid=0(root) gid=0(root)"}); else if (c == "ls") say({"bin   dev   etc   lib   mnt   proc", "root  sbin  sys   tmp   usr   www"});
  else if (c.rfind("uname", 0) == 0) say({"Linux SimRouter 5.15.150 #0 SMP mips GNU/Linux"}); else if (c == "uptime") say({" 00:42:17 up 42 min, load average: 0.08, 0.03, 0.01"}); else if (c == "free") say({"        total   used   free", "Mem:   124112  38260  85852"}); else if (c == "ps") say({"  PID USER  COMMAND", "    1 root  /sbin/procd", "  612 root  /usr/sbin/dropbear", "  840 root  /usr/sbin/uhttpd"});
  else if (c == "cat /etc/passwd") say({"root:x:0:0:root:/root:/bin/ash", "nobody:*:65534:65534:nobody:/var:/bin/false"}); else if (c == "cat /etc/shadow") say({"root:$1$SimSalt0$ThisIsNotARealHash0000:19000:0:99999:7:::"}); else if (c == "cat /etc/config/wireless") say({"config wifi-iface", "  option ssid 'SimRouter'", "  option encryption 'psk2'", "  option key 'simulated-key'"});
  else if (c == "reboot") { s_shAt = simNowUs(); line("Restarting system.", 20); } else if (c == "exit" || c.rfind("cd", 0) == 0) prompt(3); else if (c.rfind("echo ", 0) == 0) { line(c.substr(5)); prompt(8); } else { line("-ash: " + c.substr(0, c.find(' ')) + ": not found"); prompt(8); }
}
static void consoleTick() {
  bool on = simModuleName == "UART Shell" && Serial1.simOpen(); if (!on) { if (simModuleName != "UART Shell") s_sh = false; return; } if (!s_sh) { s_sh = true; s_shAt = simNowUs(); }
  if (Serial1.baudRate() != 115200) { uint8_t g[7]; for (auto& x : g) x = 0x80 | esp_random(); Serial1.simFeed(g, 7); return; }
  static const char* kBoot[] = {"U-Boot 2021.01 (SimRouter)", "DRAM:  128 MiB", "Booting kernel from 0x9f050000 ...", "[    0.000000] Linux version 5.15.150", "[    0.412003] spi-nor spi0.0: 16384 Kbytes", "[    1.208114] br-lan: port 1(eth0) entered forwarding", "[    2.660120] procd: - init complete -", "", "BusyBox v1.36.1 built-in shell (ash)", ""};
  static uint64_t at = 0; static size_t i = 0; if (s_shAt != at) { at = s_shAt; i = 0; } if (i < 10) { line(kBoot[i], 0); if (++i == 10) prompt(5); }
}
void simUartTx(HardwareSerial& s, const uint8_t* d, size_t n) {
  if (&s != &Serial1) return; static std::string b; bool sh = simModuleName == "UART Shell"; if (sh && s.baudRate() != 115200) return;
  for (size_t i = 0; i < n; i++) { char c = d[i]; if (c == '\n' || c == '\r') { if (c == '\n' && i && d[i - 1] == '\r') continue; std::string l; l.swap(b); if (sh) { line("", 0); shell(l); } else c5Cmd(l); } else { b += c; if (sh) Serial1.simFeed((const uint8_t*)&c, 1); } }
}

// ---- ESP-NOW neighbours ----
struct Friend { const char* nick; const char* mac; int rssi; }; static const Friend kPals[] = {{"n0va", "24DCC3A10B01", -47}, {"Kestrel", "24DCC3A10B02", -63}};
struct ChatMsg { char id[9]; char from[16]; char body[100]; };
static void chat(const char* from, const std::string& body, uint32_t ms) {
  simAfter(ms, [=, f = std::string(from)] { if (simModuleName != "EvilChatMesh" || !simEspNowOn()) return; ChatMsg m; memset(&m, 0, sizeof m); snprintf(m.id, 9, "%08X", (unsigned)esp_random()); strncpy(m.from, f.c_str(), 15); strncpy(m.body, body.c_str(), 99); std::string p((char*)&m, sizeof m); uint16_t c = 0xFFFF; for (uint8_t b : p) { c ^= (uint16_t)b << 8; for (int j = 0; j < 8; j++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } p += std::string((char*)&c, 2); simEspNowRx((const uint8_t*)hex(kPals[f == "Kestrel"].mac).data(), p, -50); });
}
// Totem compass wire format: 71 byte beacon, then the name and five trailing bytes
static std::string totem(const Friend& f, int k, uint8_t cmd, uint8_t ack) {
  double t = simNowUs() / 1e6; float la = 48.8561 + 0.0009 * sin(t / 55 + k * 2), lo = 2.2990 + 0.0012 * cos(t / 70 + k); size_t n = strlen(f.nick); std::string b(76 + n, '\0'); b[0] = (char)0xA7; b[1] = 0x74; b[3] = cmd; memcpy(&b[4], &la, 4); memcpy(&b[8], &lo, 4); b[12] = (char)0xFF; b[16] = k == 1 && fmod(t, 60) > 45; b[17] = 2; b[18] = ack; b[35] = 1; b[36] = 5; b[37] = 1; b[70] = n; memcpy(&b[71], f.nick, n); b[72 + n] = 1; b[75 + n] = 100; return b;
}
void simEspNowTx(const uint8_t*, const std::string& d) {
  if (simModuleName == "Totem Compass" && d.size() >= 19 && (uint8_t)d[0] == 0xA7 && d[2] == 0 && d[3] == 1) { simAfter(120, [] { if (simEspNowOn()) simEspNowRx((const uint8_t*)hex(kPals[0].mac).data(), totem(kPals[0], 0, 1, 1), -30); }); return; }
  if (simModuleName != "EvilChatMesh" || d.size() != sizeof(ChatMsg) + 2) return; ChatMsg m; memcpy(&m, d.data(), sizeof m); m.from[15] = m.body[99] = 0; std::string b = m.body; if (b == "PING") return; for (auto& p : kPals) if (!strcmp(m.from, p.nick)) return;
  if (!strcmp(m.from, "System")) { if (b.find("enter") != std::string::npos) { chat("n0va", "hey, welcome to the mesh", 1800); chat("Kestrel", "signal is good on my side", 4200); } return; }
  static const char* kSay[] = {"copy that", "nice, works from here too", "(simulated friend, but still a friend)", "try /people to see who is online", "lol"}; static unsigned i = 0; chat(kPals[i & 1].nick, b.find('?') != std::string::npos ? "good question, check the wiki" : kSay[i % 5], 1500); i++;
}
static void espNow() {
  static uint32_t n = 0; n++; if (!simEspNowOn()) return; const std::string& w = simModuleName; const Friend& f = kPals[n & 1]; auto rx = [&](const std::string& p) { simEspNowRx((const uint8_t*)hex(f.mac).data(), p, f.rssi - (int)(esp_random() % 6)); };
  if (w == "EvilChatMesh") { if (n % 2 == 0) chat(kPals[n / 2 & 1].nick, "PING", 0); }
  else if (w == "Totem Compass") { if (n % 4 < 2) rx(totem(f, n & 1, 0, 0)); }
  else if (w == "CSI Radar") { if (n % 4 < 2) rx("CSI"); }
  else if (w == "Wardriving Master") { if (n % 3) return; struct { char bssid[64], ssid[32], enc[16]; int32_t ch, rssi; int id; } m; memset(&m, 0, sizeof m); const auto& a = simAps[esp_random() % simAps.size()]; const uint8_t* b = a.bssid; snprintf(m.bssid, 64, "%02X:%02X:%02X:%02X:%02X:%02X", b[0], b[1], b[2], b[3], b[4], b[5]); strncpy(m.ssid, a.ssid, 31); strcpy(m.enc, a.auth == WIFI_AUTH_OPEN ? "OPEN" : a.auth == WIFI_AUTH_WEP ? "WEP" : a.auth == WIFI_AUTH_WPA3_PSK ? "WPA3_PSK" : "WPA2_PSK"); m.id = m.ch = a.ch; m.rssi = a.rssi; rx(std::string((char*)&m, sizeof m)); }
  else if (w == "Handshake Master") {   // one sniffer board per channel, sending the frames it caught in 245 byte fragments
    if (n % 12) return; int si = esp_random() % simStaCount(); auto fr = simHandshakeFrames(si); if (fr.empty()) return; uint8_t ch = (uint8_t)fr[0][0]; uint32_t at = 0;
    for (size_t i = 1; i < fr.size(); i++) for (size_t o = 0, k = 0; o < fr[i].size(); o += 245, k++) { size_t z = std::min<size_t>(245, fr[i].size() - o); std::string p; p += (char)z; p += '\0'; p += (char)k; p += (char)(o + z >= fr[i].size()); p += (char)ch; p += fr[i].substr(o, z); simAfter(at += 12, [p, m = std::string(f.mac)] { if (simModuleName == "Handshake Master") simEspNowRx((const uint8_t*)hex(m.c_str()).data(), p, -40); }); }
  }
}

static void gps() {
  HardwareSerial* u = nullptr; for (int p = 1; p < 3; p++) if (auto* x = HardwareSerial::simOn(p)) if (x->rxPin == 15) u = x;
  if (!u || u->baudRate() != 115200 || simModuleName == "UART Shell" || simModuleName == "ESP32C5 Serial") return; HardwareSerial& s = *u;
  double t = simNowUs() / 1e6, lat = 48.8556 + 0.0011 * sin(t / 90), lon = 2.2986 + 0.0016 * cos(t / 90); time_t now = time(nullptr); struct tm g; gmtime_r(&now, &g);
  auto out = [&](std::string b) { uint8_t x = 0; for (char c : b) x ^= c; char k[8]; snprintf(k, sizeof k, "*%02X\r\n", x); b = "$" + b + k; s.simFeed((const uint8_t*)b.data(), b.size()); };
  auto dm = [](double v, int w) { v = fabs(v); int d = v; char b[24]; snprintf(b, sizeof b, w == 2 ? "%02d%08.5f" : "%03d%08.5f", d, (v - d) * 60); return std::string(b); }; char b[128];
  snprintf(b, sizeof b, "GNRMC,%02d%02d%02d.00,A,%s,N,%s,E,2.4,084.4,%02d%02d%02d,,,A", g.tm_hour, g.tm_min, g.tm_sec, dm(lat, 2).c_str(), dm(lon, 3).c_str(), g.tm_mday, g.tm_mon + 1, g.tm_year % 100); out(b);
  snprintf(b, sizeof b, "GNGGA,%02d%02d%02d.00,%s,N,%s,E,1,11,0.9,38.2,M,47.0,M,,", g.tm_hour, g.tm_min, g.tm_sec, dm(lat, 2).c_str(), dm(lon, 3).c_str()); out(b);
}
void simChipsBegin(); void simAirBegin();
void simPeersBegin() { simChipsBegin(); simAirBegin(); simEvery(1000, gps); simEvery(250, espNow); simEvery(180, consoleTick); simEvery(700, c5Air); }
