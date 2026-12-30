// Invented BLE neighbourhood. Every address and name here is made up.
#include "ble.h"
#include "rt.h"
#include <BLEDevice.h>
#include <esp_random.h>
#include <cmath>
#include <cstring>

static SimBle dev(const char* mac, uint8_t type, int rssi, std::string adv, uint32_t every = 400, std::vector<SimSvc> g = {}) { SimBle b; memcpy(b.mac, hex(mac).data(), 6); b.type = type; b.rssi = rssi; b.adv = std::move(adv); b.every = every; b.gatt = std::move(g); return b; }
static SimSvc gap(const char* n) { return {"1800", {{"2a00", 2, n}, {"2a01", 2, hex("4000")}}}; }
static SimSvc info(const char* mf, const char* model, const char* fw) { return {"180a", {{"2a29", 2, mf}, {"2a24", 2, model}, {"2a26", 2, fw}}}; }
static SimSvc batt(char pct) { return {"180f", {{"2a19", 2 | 16, std::string(1, pct)}}}; }
static std::string le32(int32_t v) { return std::string((char*)&v, 4); }

// ChameleonUltra: SOF 0x11 0xEF, cmd, status, len (big endian), LRC per section.
static std::string cuFrame(uint16_t cmd, uint16_t st, const std::string& d) {
  auto lrc = [](const std::string& s) { uint8_t x = 0; for (uint8_t c : s) x += c; return (char)(uint8_t)(0x100 - x); };
  std::string f = {0x11, (char)0xEF}; std::string h = {(char)(cmd >> 8), (char)cmd, (char)(st >> 8), (char)st, (char)(d.size() >> 8), (char)d.size()}; f += h; f += lrc(h); f += d; f += lrc(d); return f;
}
static void chameleon(BLERemoteCharacteristic* c, const std::string& w) {
  static uint8_t mode = 0, slot = 0; static std::string emu(16 * 64, 0); static bool e1 = [] { std::string b0 = hex("DEADBE EF 22 08 04 00 01 02 03 04 05 06 07 08"); b0.resize(16); emu.replace(0, 16, b0); return true; }(); (void)e1;
  if (w.size() < 10) return; uint16_t cmd = (uint8_t)w[2] << 8 | (uint8_t)w[3]; std::string d = w.substr(9, w.size() - 10), r; uint16_t st = 0x68;
  switch (cmd) {
    case 1000: r = hex("0200"); break; case 1001: if (d.size()) mode = d[0]; break; case 1002: r = std::string(1, mode); break; case 1003: if (d.size()) slot = d[0]; break; case 1018: r = std::string(1, slot); break;
    case 1011: r = hex("C1A0F3E27B4490D5"); break; case 1025: r = hex("0F A0 55"); break; case 1019: for (int i = 0; i < 8; i++) r += hex(i < 3 ? "03E9 0064" : "0000 0000"); break; case 1023: for (int i = 0; i < 8; i++) r += hex(i < 3 ? "01 01" : "00 00"); break;
    case 2000: st = 0; r = hex("04 A1B2C3D4 0400 08 00"); break; case 2008: st = 0; r = hex("A1B2C3D4 04 08 04 00 62 63 64 65 66 67 68 69"); break; case 3000: st = 0x40; r = hex("1A2B3C4D5E"); break; case 3001: st = 0x40; break; case 5001: r = hex("1A2B3C4D5E"); break;
    case 4000: if (d.size() >= 17) { size_t o = (uint8_t)d[0] * 16; if (o + d.size() - 1 <= emu.size()) emu.replace(o, d.size() - 1, d.substr(1)); } break; case 4008: if (d.size() >= 2) r = emu.substr((uint8_t)d[0] * 16, (uint8_t)d[1] * 16); break; case 4018: r = hex("04 DEADBEEF 0400 08 00"); break; case 4005: r = le32(0); break;
    default: break;
  }
  std::string f = cuFrame(cmd, st, r); auto* cli = c->getRemoteService()->getClient();
  simAfter(15, [=] { if (!cli->isConnected()) return; for (auto& s : *cli->getServices()) for (auto& x : *s.second->getCharacteristics()) if (x.second->canNotify()) for (size_t o = 0; o < f.size(); o += 240) x.second->simNotify((const uint8_t*)f.data() + o, std::min<size_t>(240, f.size() - o)); });
}

std::vector<SimBle> simBle;
void simBleWorld() {
  auto led = [](const char* svc, const char* chr) { return std::vector<SimSvc>{gap("LED"), {svc, {{chr, 4 | 8 | 16, "", [](BLERemoteCharacteristic*, const std::string& v) { char h[49] = ""; for (size_t i = 0; i < v.size() && i < 16; i++) sprintf(h + i * 3, "%02X ", (uint8_t)v[i]); simEvent("ledstrip", h); }}}}}; };
  simBle = {
    // Flippers: three colours, one spoofed MAC
    dev("80E126A17C02", 0, -52, advFlags() + advName("Flipper Ryuk") + adv16(0x3081), 500), dev("80E1274B90D3", 0, -68, advFlags() + advName("Flipper Amber") + adv16(0x3082), 600), dev("0CFA22713E58", 0, -80, advFlags() + advName("Flipper Zorro") + adv16(0x3083), 700),
    dev("C25F11D09A34", 1, -61, advFlags() + advName("Flipper Fakey") + adv16(0x3082), 900),
    // A prankster spamming pairing popups
    dev("4E9012AB77C1", 1, -58, advMfg(0x004C, hex("0719070E2075AA3001000045121212000000000000000000")), 1500), dev("6B21F0349E15", 1, -57, advMfg(0x0006, hex("03008054657374")), 2600),
    // Apple
    dev("5C8812F47A09", 1, -47, advFlags() + advMfg(0x004C, hex("0719010E202B998F01000900000000000000000000000000")), 300), dev("7A15C39E0B42", 1, -55, advFlags() + advMfg(0x004C, hex("10057B1C4A9D20")), 250), dev("61D3885AF217", 1, -63, advFlags() + advMfg(0x004C, hex("1006279E5B2C1144")), 350),
    dev("4833B90C6DE4", 1, -70, advFlags() + advMfg(0x004C, hex("0E060104570403FF 1005475A1B2C3D")), 500), dev("55A07E19C8F0", 1, -74, advFlags() + advMfg(0x004C, hex("0906 03AA C0A80123")), 700), dev("6FE24D9031AB", 1, -66, advMfg(0x004C, hex("0C0E 0021A47B19C2D4E5F60718293A4B")), 800),
    // Lost AirTags / Find My
    dev("F1A2094CDE81", 1, -49, advMfg(0x004C, hex("1219 10 8C2F19A47B30D5E6F708192A3B4C5D6E7F8091A2B3C4 01 00")), 900), dev("D7630EB2914F", 1, -73, advMfg(0x004C, hex("1219 50 11D2E3F405162738495A6B7C8D9EAFB0C1D2E3F405162 0300")), 1200), dev("E90B57C41D26", 1, -81, advMfg(0x004C, hex("0719 05 0055 10 000001A2B3C4D5E6F708192A3B4C5D6E7F80")), 1500),
    // Trackers and beacons
    dev("CA1177E05B3D", 1, -69, advFlags() + advSd16(0xFD5A, hex("1320A4B7C9D8E1F20314253647586970")), 900), dev("D01A4F8839CE", 1, -76, advSd16(0xFEED, hex("0200A1B2C3D4E5F6")), 1100),
    dev("AC233F5A10B7", 0, -59, advFlags() + advMfg(0x004C, hex("0215 E2C56DB5DFFB48D2B060D0F5A71096E0 0001 0010 C5")), 500), dev("AC233F5A10C9", 0, -72, advFlags() + advMfg(0x004C, hex("0215 F7826DA64FA24E988024BC5B71E0893E 0007 0142 C3")), 600),
    dev("AC233F6B22D1", 0, -64, advFlags() + adv16(0xFEAA) + advSd16(0xFEAA, hex("10 EB 02 65 76 69 6C 6D 35 07")), 700), dev("AC233F6B22E5", 0, -67, advFlags() + adv16(0xFEAA) + advSd16(0xFEAA, hex("00 E7 A1B2C3D4E5F60718293A 000000000042 0000")), 900), dev("AC233F6B22F8", 0, -71, advFlags() + adv16(0xFEAA) + advSd16(0xFEAA, hex("20 00 0BE1 1740 0001E240 0036EE80")), 1000),
    // Google Fast Pair headsets
    dev("2811A57C90E4", 0, -56, advFlags() + advSd16(0xFE2C, hex("CD8256")) + advName("Bose NC 700"), 450), dev("38184C02B7DA", 0, -65, advFlags() + advSd16(0xFE2C, hex("0E30C3")), 650), dev("74451F9DE033", 0, -78, advFlags() + advSd16(0xFE2C, hex("00 90 A1B2C3D4 11 5E")), 900),
    // Suspicious serial module near a payment terminal
    dev("201604281937", 0, -54, advFlags() + advName("HC-05"), 1400, {gap("HC-05"), {"ffe0", {{"ffe1", 2 | 8 | 16, "OK+READY"}}}}),
    // Drones broadcasting Remote ID
    dev("90AF2207C4B1", 1, -71, advSd16(0xFFFA, hex("0D 01") + hex("02 12") + "1581F5SIM00DR0NE0042" + std::string(3, '\0')), 900),
    dev("90AF2207C4B1", 1, -71, advSd16(0xFFFA, hex("0D 02 12 20 5A 14 00") + le32(488571000) + le32(22991000) + hex("C409C409D0074A330A00") + std::string(2, '\0')), 1000),
    // Everyday gadgets, all connectable
    dev("A4C1387F2E10", 0, -60, advFlags() + advName("LYWSD03 Thermo") + adv16(0x181A), 700, {gap("LYWSD03 Thermo"), info("DemoTech", "TH-03", "1.0.4"), batt(81), {"181a", {{"2a6e", 2 | 16, hex("3A08")}, {"2a6f", 2 | 16, hex("7C12")}}}}),
    dev("E8315BD20A77", 1, -62, advFlags() + advName("FitBand 7") + adv16(0x180D), 650, {gap("FitBand 7"), info("DemoFit", "FB7", "3.2.1"), batt(64), {"180d", {{"2a37", 16, hex("0048")}, {"2a38", 2, hex("02")}}}}),
    dev("D8A01D44B6F2", 0, -67, advFlags() + advName("SmartLock-7F"), 800, {gap("SmartLock-7F"), info("OpenDoor", "SL-1", "0.9b"), batt(37), {"6e400001-b5a3-f393-e0a9-e50e24dcca9e", {{"6e400002-b5a3-f393-e0a9-e50e24dcca9e", 4 | 8, ""}, {"6e400003-b5a3-f393-e0a9-e50e24dcca9e", 16, "LOCKED"}}}}),
    dev("CC5D3E9A0471", 1, -58, advFlags() + adv128("6e400001-b5a3-f393-e0a9-e50e24dcca9e") , 500, {gap("ChameleonUltra"), {"6e400001-b5a3-f393-e0a9-e50e24dcca9e", {{"6e400002-b5a3-f393-e0a9-e50e24dcca9e", 4 | 8, "", chameleon}, {"6e400003-b5a3-f393-e0a9-e50e24dcca9e", 16, ""}}}}),
    // BLE LED strips and bulbs
    dev("BE5814A07C01", 0, -51, advFlags() + advName("ELK-BLEDOM"), 500, led("fff0", "fff3")), dev("FF23450B19E2", 0, -63, advFlags() + advName("Triones-A1B2"), 600, led("ffd5", "ffd9")), dev("A4C138D95E60", 0, -72, advFlags() + advName("ihoment_H6159"), 800, led("00010203-0405-0607-0809-0a0b0c0d1910", "00010203-0405-0607-0809-0a0b0c0d2b11")), dev("FF1100C3D204", 0, -69, advFlags() + advName("SP110E"), 700, led("ffe0", "ffe1")),
    // BitChat nodes
    dev("5B90E2147DC6", 1, -60, advFlags() + adv128("F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C"), 500, {{"F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C", {{"A1B2C3D4-E5F6-4A5B-8C9D-0E1F2A3B4C5D", 2 | 4 | 8 | 16, ""}}}}), dev("49C70A3BE815", 1, -75, advFlags() + adv128("F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C"), 700, {{"F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C", {{"A1B2C3D4-E5F6-4A5B-8C9D-0E1F2A3B4C5D", 2 | 4 | 8 | 16, ""}}}}),
  };
  simBle[simBle.size() - 7].adv += "";   // ChameleonUltra puts its name in the scan response, merged below
  for (auto& b : simBle) if (b.mac[0] == 0xCC && b.mac[1] == 0x5D) b.adv += advName("ChameleonUltra");
  // Phones that pair with whatever keyboard / node the firmware advertises
  simEvery(500, [] { static uint32_t since = 0; auto* s = BLEDevice::getServer(); uint32_t now = simNowUs() / 1000; if (!s || !BLEDevice::getAdvertising()->on || s->conns) { since = 0; return; } if (!since) since = now; if (now - since > 6000) { static const uint8_t m[6] = {0x5E, 0x2A, 0x71, 0x0C, 0x44, 0x91}; s->simConnect(m); } });
}
