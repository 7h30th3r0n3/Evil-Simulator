// Simulated BLE controller: advertisers and GATT servers come from simBle (world_ble.cpp).
#include "ble.h"
#include "rt.h"
#include <BLEDevice.h>
#include <esp_random.h>

static int hv(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
std::string hex(const char* h) { std::string o; int a = -1; for (; *h; h++) { int v = hv(*h); if (v < 0) continue; if (a < 0) a = v; else { o += (char)(a << 4 | v); a = -1; } } return o; }
static std::string ad(uint8_t t, const std::string& d) { std::string o; o += (char)(d.size() + 1); o += (char)t; return o + d; }
static std::string le16(uint16_t u) { return {(char)(u & 0xFF), (char)(u >> 8)}; }
std::string advName(const char* n) { return ad(0x09, n); } std::string advFlags() { return ad(0x01, "\x06"); } std::string advMfg(uint16_t c, const std::string& d) { return ad(0xFF, le16(c) + d); }
std::string adv16(uint16_t u) { return ad(0x03, le16(u)); } std::string advSd16(uint16_t u, const std::string& d) { return ad(0x16, le16(u) + d); } std::string adv128(const char* u) { std::string b = hex(u); return ad(0x07, std::string(b.rbegin(), b.rend())); }

// ---- UUID / address ----
BLEUUID::BLEUUID(String s) { std::string h = hex(s.c_str()); if (h.size() == 2) { v_ = true; bits_ = 16; u_ = (uint8_t)h[0] << 8 | (uint8_t)h[1]; } else if (h.size() == 4) { v_ = true; bits_ = 32; for (char c : h) u_ = u_ << 8 | (uint8_t)c; } else if (h.size() == 16) { v_ = true; bits_ = 128; memcpy(b_, h.data(), 16); } }
BLEUUID::BLEUUID(const uint8_t* p, size_t n, bool msb) { v_ = true; if (n == 2) { bits_ = 16; u_ = msb ? p[0] << 8 | p[1] : p[1] << 8 | p[0]; } else if (n == 4) { bits_ = 32; for (int i = 0; i < 4; i++) u_ = u_ << 8 | p[msb ? i : 3 - i]; } else { bits_ = 128; for (int i = 0; i < 16; i++) b_[i] = p[msb ? i : 15 - i]; } }
std::vector<uint8_t> BLEUUID::full() const { std::vector<uint8_t> o(16, 0); if (!v_) return o; if (bits_ == 128) { o.assign(b_, b_ + 16); return o; } static const uint8_t base[16] = {0, 0, 0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0x80, 0x5F, 0x9B, 0x34, 0xFB}; o.assign(base, base + 16); o[0] = u_ >> 24; o[1] = u_ >> 16; o[2] = u_ >> 8; o[3] = u_; return o; }
BLEUUID BLEUUID::to128() const { auto f = full(); return BLEUUID(f.data(), 16, true); }
String BLEUUID::toString() const { char s[40]; auto f = full(); const uint8_t* b = f.data(); snprintf(s, sizeof s, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]); return s; }
BLEAddress::BLEAddress(const String& s, uint8_t t) : type_(t) { std::string h = hex(s.c_str()); if (h.size() == 6) memcpy(a_, h.data(), 6); }
String BLEAddress::toString() const { char s[18]; snprintf(s, sizeof s, "%02x:%02x:%02x:%02x:%02x:%02x", a_[0], a_[1], a_[2], a_[3], a_[4], a_[5]); return s; }

// ---- advertisement parsing ----
void BLEAdvertisedDevice::simSet(const uint8_t mac[6], uint8_t type, int rssi, const std::vector<uint8_t>& p, bool conn) {
  addr_ = BLEAddress(mac, type); rssi_ = rssi; pl_ = p; conn_ = conn;
  for (size_t i = 0; i + 1 < p.size();) { uint8_t n = p[i]; if (!n || i + n >= p.size() + 0u + 1u) break; uint8_t t = p[i + 1]; const uint8_t* d = &p[i] + 2; size_t l = n - 1;
    switch (t) { case 0x08: case 0x09: name_ = String((const char*)d, l); break; case 0xFF: mfg_ = String((const char*)d, l); break; case 0x0A: if (l) { tx_ = d[0]; haveTx_ = true; } break; case 0x19: if (l >= 2) app_ = d[0] | d[1] << 8; break;
      case 0x02: case 0x03: for (size_t k = 0; k + 1 < l; k += 2) su_.push_back(BLEUUID(d + k, 2, false)); break; case 0x06: case 0x07: for (size_t k = 0; k + 15 < l; k += 16) su_.push_back(BLEUUID(d + k, 16, false)); break;
      case 0x16: if (l >= 2) { sdu_.push_back(BLEUUID(d, 2, false)); sd_.push_back(String((const char*)d + 2, l - 2)); } break; case 0x21: if (l >= 16) { sdu_.push_back(BLEUUID(d, 16, false)); sd_.push_back(String((const char*)d + 16, l - 16)); } break; }
    i += n + 1; }
}

// ---- scan ----
static BLEScan* s_scan = nullptr; static bool s_init = false;
void BLEScan::simPump() {
  if (!on_) return; uint32_t now = simNowUs() / 1000;
  if (until_ && now >= until_) { on_ = false; if (done_) { auto d = done_; done_ = nullptr; d(res_); } return; }
  for (size_t i = 0; i < simBle.size() && on_; i++) { auto& b = simBle[i]; if (b.hidden || now < b.next) continue; b.next = now + b.every / 2 + esp_random() % b.every; 
    std::string key((char*)b.mac, 6); bool first = !seen_[key]++; if (!first && !dup_ && !cb_) continue;
    BLEAdvertisedDevice d; d.simSet(b.mac, b.type, b.rssi + (int)(esp_random() % 9) - 4, std::vector<uint8_t>(b.adv.begin(), b.adv.end()), !b.gatt.empty());
    if (first) res_.v.push_back(d);
    if (cb_ && (first || dup_)) cb_->onResult(d); }
}
static void hook() { static bool h = false; if (!h) { h = true; simEvery(20, [] { if (s_scan) s_scan->simPump(); }); } }
bool BLEScan::start(uint32_t sec, void (*done)(BLEScanResults), bool cont) { hook(); if (!cont) clearResults(); on_ = true; done_ = done; until_ = sec ? simNowUs() / 1000 + sec * 1000 : 0; for (auto& b : simBle) b.next = simNowUs() / 1000 + esp_random() % (b.every + 1); return true; }
BLEScanResults* BLEScan::start(uint32_t sec, bool cont) { start(sec, nullptr, cont); while (on_ && simInTask()) delay(20); return &res_; }
bool BLEScan::stop() { on_ = false; return true; } void BLEScan::clearResults() { res_.v.clear(); seen_.clear(); }

// ---- advertising ----
static void put(String& p, uint8_t t, const std::string& d) { std::string a = ad(t, d); p += String(a.data(), a.size()); }
static std::string le(BLEUUID u) { auto f = u.full(); if (u.bitSize() == 16) return {(char)f[3], (char)f[2]}; return std::string(f.rbegin(), f.rend()); }
void BLEAdvertisementData::setAppearance(uint16_t a) { put(p_, 0x19, le16(a)); } void BLEAdvertisementData::setCompleteServices(BLEUUID u) { put(p_, u.bitSize() == 16 ? 3 : 7, le(u)); } void BLEAdvertisementData::setPartialServices(BLEUUID u) { put(p_, u.bitSize() == 16 ? 2 : 6, le(u)); } void BLEAdvertisementData::setFlags(uint8_t f) { put(p_, 1, std::string(1, (char)f)); }
void BLEAdvertisementData::setManufacturerData(String d) { put(p_, 0xFF, std::string(d.c_str(), d.length())); } void BLEAdvertisementData::setName(String n) { put(p_, 9, n.c_str()); } void BLEAdvertisementData::setShortName(String n) { put(p_, 8, n.c_str()); } void BLEAdvertisementData::setServiceData(BLEUUID u, String d) { put(p_, u.bitSize() == 16 ? 0x16 : 0x21, le(u) + std::string(d.c_str(), d.length())); }
bool BLEAdvertising::start(uint32_t, void (*)(BLEAdvertising*)) { on = true; static uint64_t last = 0; if (simNowUs() - last > 150000) { last = simNowUs(); std::string n = name.c_str(); for (size_t i = 0; i + 1 < adv.length();) { uint8_t l = adv[i], t = adv[i + 1]; if (!l) break; if (t == 9 || t == 8) n = std::string(adv.c_str() + i + 2, std::min<size_t>(l - 1, adv.length() - i - 2)); i += l + 1; } simEvent("bleadv", n.c_str()); } return true; }
bool BLEAdvertising::stop() { on = false; return true; }

// ---- server: a phone connects a few seconds after advertising starts ----
static BLEServer* s_srv = nullptr; static BLEAdvertising s_adv; BLESecurityCallbacks* BLEDevice::sec = nullptr; String BLEDevice::name;
BLEAdvertising* BLEServer::getAdvertising() { return &s_adv; }
void BLEServer::simConnect(const uint8_t m[6]) { if (conns) return; conns = 1; memset(&desc, 0, sizeof desc); for (int i = 0; i < 6; i++) desc.peer_id_addr.val[i] = desc.peer_ota_addr.val[i] = m[5 - i]; desc.sec_state.encrypted = desc.sec_state.bonded = desc.sec_state.authenticated = 1; if (cb) { cb->onConnect(this); cb->onConnect(this, &desc); cb->onMtuChanged(this, &desc, 247); } if (BLEDevice::sec) BLEDevice::sec->onAuthenticationComplete(&desc); for (auto* s : svcs) for (auto* c : s->ch) if (c->cb) c->cb->onSubscribe(c, &desc, 1); simEvent("blepeer", "connected"); }
void BLEServer::simDisconnect() { if (!conns) return; conns = 0; if (cb) { cb->onDisconnect(this); cb->onDisconnect(this, &desc); } simEvent("blepeer", ""); }

// ---- client ----
BLEClient::~BLEClient() { for (auto& s : svcs) { for (auto& c : s.second->chars) delete c.second; delete s.second; } }
bool BLEClient::connect(BLEAddress a, uint8_t, uint32_t) {
  delay(350); for (auto& s : svcs) { for (auto& c : s.second->chars) delete c.second; delete s.second; } svcs.clear();
  for (size_t i = 0; i < simBle.size(); i++) if (!memcmp(simBle[i].mac, a.getNative(), 6)) { if (simBle[i].gatt.empty()) break; dev = i; peer = a; on = true; uint16_t h = 1;
    for (auto& s : simBle[i].gatt) { auto* rs = new BLERemoteService; rs->uuid = BLEUUID(s.uuid.c_str()); rs->client = this; rs->handle = h++; for (auto& c : s.chars) { auto* rc = new BLERemoteCharacteristic; rc->uuid = BLEUUID(c.uuid.c_str()); rc->props = c.props; rc->handle = h += 2; rc->value = String(c.value.data(), c.value.size()); rc->svc = rs; rs->chars[rc->uuid.toString().c_str()] = rc; rs->byHandle[rc->handle] = rc; } svcs[rs->uuid.toString().c_str()] = rs; }
    if (cb) cb->onConnect(this); return true; }
  delay(1500); return false;
}
int BLEClient::disconnect(uint8_t) { if (on) { on = false; if (cb) cb->onDisconnect(this); } return 0; }
String BLERemoteCharacteristic::readValue() { delay(30); return value; }
bool BLERemoteCharacteristic::writeValue(uint8_t* d, size_t n, bool) { if (!svc || !svc->client || !svc->client->on) return false; delay(8); value = String((const char*)d, n); auto& b = simBle[svc->client->dev]; for (auto& s : b.gatt) for (auto& c : s.chars) if (BLEUUID(c.uuid.c_str()) == uuid) { c.value.assign((char*)d, n); if (c.onWrite) c.onWrite(this, c.value); } return true; }

void BLEDevice::init(String n) { s_init = true; name = n; s_adv.name = n; } bool BLEDevice::getInitialized() { return s_init; }
void BLEDevice::deinit(bool) { s_init = false; if (s_scan) { s_scan->stop(); s_scan->setAdvertisedDeviceCallbacks(nullptr); } s_adv.stop(); if (s_srv) { s_srv->simDisconnect(); s_srv = nullptr; } }
BLEClient* BLEDevice::createClient() { return new BLEClient; } BLEServer* BLEDevice::createServer() { if (!s_srv) s_srv = new BLEServer; return s_srv; } BLEServer* BLEDevice::getServer() { return s_srv; } BLEScan* BLEDevice::getScan() { if (!s_scan) s_scan = new BLEScan; return s_scan; } BLEAdvertising* BLEDevice::getAdvertising() { return &s_adv; }
BLEAddress BLEDevice::getAddress() { static const uint8_t m[6] = {0x34, 0xB7, 0xDA, 0x5E, 0x71, 0x12}; return BLEAddress(m); }
struct ble_hs_cfg_t ble_hs_cfg;
extern "C" { int ble_hs_is_enabled(void) { return s_init; } int ble_gap_conn_cancel(void) { return 0; } int ble_store_clear(void) { return 0; } int ble_store_util_delete_peer(const ble_addr_t*) { return 0; } int ble_svc_gap_device_name_set(const char* n) { s_adv.name = n; return 0; } int ble_svc_gap_device_appearance_set(uint16_t) { return 0; } }
