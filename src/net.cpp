#include "net.h"
#include "rt.h"
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <USB.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#include <lwip/priv/tcp_priv.h>
#include <esp_now.h>
#include <map>

// ================= connections =================
void SimConn::send(const std::string& d, uint32_t ms) { uint64_t t = std::max<uint64_t>(simNowUs() + ms * 1000ull, lastAt); lastAt = t; pend.push_back({t, d, false}); }
void SimConn::fin(uint32_t ms) { uint64_t t = std::max<uint64_t>(simNowUs() + ms * 1000ull, lastAt); lastAt = t; pend.push_back({t, "", true}); }
void SimConn::pump() { while (!pend.empty() && pend.front().at <= simNowUs()) { rx += pend.front().d; if (pend.front().fin) open = false; pend.pop_front(); } }
void SimConn::fromFirmware(const uint8_t* d, size_t n) {
  if (auto p = peer.lock()) { p->send(std::string((const char*)d, n), 1); return; }
  in.append((const char*)d, n); if (in.size() > 400000) in.erase(0, in.size() - 100000);
  if (onData) { auto self = shared_from_this(); simAfter(1, [self] { if (self->onData && !self->in.empty()) self->onData(*self); }); }
}
void SimConn::close() { if (!open && pend.empty()) return; open = false; pend.clear(); if (auto p = peer.lock()) p->fin(1); if (onClose) { auto f = onClose; onClose = nullptr; f(*this); } }

std::string SimHttpReq::header(const char* n) const {
  std::string low = head, k = std::string("\r\n") + n + ":"; for (auto& c : low) c = tolower(c); for (auto& c : k) c = tolower(c);
  size_t p = low.find(k); if (p == std::string::npos) return ""; p += k.size(); size_t e = head.find("\r\n", p); std::string v = head.substr(p, e - p); while (!v.empty() && v[0] == ' ') v.erase(0, 1); return v;
}
std::string httpResp(int code, const std::string& type, const std::string& body, const std::string& extra) {
  const char* t = code == 200 ? "OK" : code == 401 ? "Unauthorized" : code == 404 ? "Not Found" : code == 302 ? "Found" : code == 201 ? "Created" : code == 500 ? "Internal Server Error" : "Status";
  return "HTTP/1.1 " + std::to_string(code) + " " + t + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\n" + extra + "Connection: close\r\n\r\n" + body;
}
void httpServe(SimConn& c, const std::function<std::string(SimConn&, const SimHttpReq&)>& h) {
  for (;;) {
    size_t e = c.in.find("\r\n\r\n"); if (e == std::string::npos) return;
    SimHttpReq r; r.head = c.in.substr(0, e + 2); size_t a = r.head.find(' '), b = r.head.find(' ', a + 1); if (a == std::string::npos || b == std::string::npos) { c.in.clear(); return; }
    r.method = r.head.substr(0, a); r.path = r.head.substr(a + 1, b - a - 1); r.host = c.host; size_t len = atoi(r.header("Content-Length").c_str());
    if (c.in.size() < e + 4 + len) return; r.body = c.in.substr(e + 4, len); c.in.erase(0, e + 4 + len);
    std::string out = h(c, r); if (out.empty()) return;
    c.send(out, 12); if (out.find("Connection: close") != std::string::npos) { c.fin(1); return; }
  }
}

static std::map<uint16_t, NetworkServer*>& servers() { static std::map<uint16_t, NetworkServer*> m; return m; }
static std::vector<NetworkUDP*>& udps() { static std::vector<NetworkUDP*> v; return v; }
bool simListening(uint16_t p) { return servers().count(p); }
bool simUdpBound(uint16_t p) { for (auto* u : udps()) if (u->localPort() == p) return true; return false; }
ConnP simDial(uint16_t port, IPAddress from) { auto it = servers().find(port); if (it == servers().end()) return nullptr; auto c = std::make_shared<SimConn>(); c->rip = from; c->rport = 40000 + esp_random() % 20000; c->lport = port; c->lip = simApUp() ? WiFi.softAPIP() : WiFi.localIP(); it->second->simAccept(c); return c; }

void NetworkServer::begin(uint16_t p) { if (p) port_ = p; on_ = true; servers()[port_] = this; }
void NetworkServer::end() { if (on_) { auto it = servers().find(port_); if (it != servers().end() && it->second == this) servers().erase(it); } on_ = false; q_.clear(); }
NetworkClient NetworkServer::available() { ::millis(); if (q_.empty()) return NetworkClient(); auto c = q_.front(); q_.pop_front(); return NetworkClient(c); }

int NetworkClient::connect(const char* h, uint16_t p, int32_t to) { IPAddress ip; if (!WiFi.hostByName(h, ip)) return 0; int r = connect(ip, p, to); if (r && c_) c_->host = h; return r; }
int NetworkClient::connect(IPAddress ip, uint16_t port, int32_t to) {
  c_ = nullptr; if (to <= 0) to = 3000;
  bool self = ip[0] == 127 || ip == WiFi.localIP() || (simApUp() && ip == WiFi.softAPIP());
  if (self) {
    if (!servers().count(port)) { delay(2); return 0; }
    auto a = std::make_shared<SimConn>(), b = std::make_shared<SimConn>(); a->peer = b; b->peer = a; a->rip = b->rip = ip; a->rport = b->lport = port; b->rport = a->lport = 50000; servers()[port]->simAccept(b);
    static std::deque<ConnP> keep; keep.push_back(b); if (keep.size() > 16) keep.pop_front(); c_ = a; return 1;
  }
  if (!simStaUp()) { delay(20); return 0; }
  bool lan = ip[0] == simStaIp()[0] && ip[1] == simStaIp()[1] && ip[2] == simStaIp()[2];
  if (lan && WiFi.SSID().startsWith("ardrone")) { delay(6); if (ip[3] != 1 || port != 5556) return 0; }   // the drone is alone on its own network
  else if (lan) { SimHost* h = simHostAt(ip); if (!h) { delay(std::min<int32_t>(to, 3000)); return 0; } if (std::find(h->ports.begin(), h->ports.end(), port) == h->ports.end()) { delay(3); return 0; } delay(4 + esp_random() % 6); }
  else delay(28 + esp_random() % 20);
  c_ = std::make_shared<SimConn>(); c_->rip = ip; c_->rport = port; c_->lip = simStaIp(); c_->lport = 49152 + esp_random() % 9000; c_->tls = tls_; c_->host = ip.toString().c_str();
  auto k = c_; simAfter(0, [k] { simService(*k); if (k->onData && !k->in.empty()) k->onData(*k); });
  return 1;
}
size_t NetworkClient::write(const uint8_t* b, size_t n) { if (!c_ || !c_->open) return 0; c_->fromFirmware(b, n); if (simInTask() && n > 256) delay(1); return n; }
size_t NetworkClient::write(Stream& s) { size_t n = 0; uint8_t b[512]; int r; while ((r = s.available()) > 0) { r = s.readBytes((char*)b, std::min(r, 512)); if (r <= 0) break; n += write(b, r); } return n; }
size_t NetworkClient::write(Stream& s, size_t len) { size_t n = 0; uint8_t b[512]; while (n < len) { int r = s.readBytes((char*)b, std::min<size_t>(len - n, 512)); if (r <= 0) break; n += write(b, r); } return n; }
int NetworkClient::available() { ::millis(); if (!c_) return 0; c_->pump(); return c_->rx.size(); }
int NetworkClient::read() { uint8_t b; return read(&b, 1) == 1 ? b : -1; }
int NetworkClient::read(uint8_t* b, size_t n) { if (!available()) return -1; n = std::min(n, c_->rx.size()); if (b) memcpy(b, c_->rx.data(), n); c_->rx.erase(0, n); return n; }
int NetworkClient::peek() { return available() ? (uint8_t)c_->rx[0] : -1; }
void NetworkClient::clear() { if (available()) c_->rx.clear(); }
size_t NetworkClient::readBytes(char* b, size_t n) { size_t got = 0; uint32_t t0 = ::millis(); uint32_t to = Stream::getTimeout(); if (!to) to = 1000; while (got < n) { int r = read((uint8_t*)b + got, n - got); if (r > 0) { got += r; t0 = ::millis(); continue; } if (!connected() || ::millis() - t0 > to) break; delay(1); } return got; }
void NetworkClient::stop() { if (c_) c_->close(); c_ = nullptr; }
uint8_t NetworkClient::connected() { if (!c_) return 0; ::millis(); c_->pump(); return c_->open || !c_->rx.empty() || !c_->pend.empty(); }
IPAddress NetworkClient::remoteIP() const { return c_ ? c_->rip : IPAddress((uint32_t)0); } uint16_t NetworkClient::remotePort() const { return c_ ? c_->rport : 0; }
IPAddress NetworkClient::localIP() const { return c_ ? c_->lip : IPAddress((uint32_t)0); } uint16_t NetworkClient::localPort() const { return c_ ? c_->lport : 0; }

// ================= UDP =================
uint8_t NetworkUDP::begin(uint16_t p) { stop(); port_ = p ? p : 50000 + esp_random() % 10000; on_ = true; udps().push_back(this); return 1; }
void NetworkUDP::stop() { auto& v = udps(); v.erase(std::remove(v.begin(), v.end(), this), v.end()); on_ = false; q_.clear(); cur_.clear(); pos_ = 0; port_ = 0; }
int NetworkUDP::beginPacket(IPAddress ip, uint16_t p) { if (!on_) begin((uint16_t)0); dip_ = ip; dport_ = p; tx_.clear(); return 1; }
int NetworkUDP::beginPacket(const char* h, uint16_t p) { IPAddress ip; return WiFi.hostByName(h, ip) ? beginPacket(ip, p) : 0; }
int NetworkUDP::endPacket() { std::string d((char*)tx_.data(), tx_.size()); tx_.clear(); if (simStaUp() || simApUp()) simUdpOut(*this, dip_, dport_, d); return 1; }
int NetworkUDP::parsePacket() { ::millis(); if (q_.empty() || q_.front().at * 1000ull > simNowUs()) return 0; auto& p = q_.front(); cur_ = std::move(p.d); rip_ = p.ip; rport_ = p.port; pos_ = 0; q_.pop_front(); return cur_.size(); }
int NetworkUDP::read(unsigned char* b, size_t n) { n = std::min(n, cur_.size() - pos_); if (!n) return 0; memcpy(b, cur_.data() + pos_, n); pos_ += n; return n; }
void NetworkUDP::simFeed(IPAddress f, uint16_t p, std::vector<uint8_t> d, uint32_t ms) { if (q_.size() < 64) { uint32_t at = simNowUs() / 1000 + ms; auto it = q_.end(); while (it != q_.begin() && (it - 1)->at > at) --it; q_.insert(it, {f, p, std::move(d), at}); } }
bool simUdpIn(uint16_t port, IPAddress f, uint16_t fp, const std::string& d) { for (auto* u : udps()) if (u->localPort() == port) { u->simFeed(f, fp, std::vector<uint8_t>(d.begin(), d.end())); return true; } return false; }

// ================= WiFi station / access point =================
static struct { wifi_mode_t mode = WIFI_MODE_NULL; wl_status_t st = WL_DISCONNECTED; String ssid, pass, lastSsid, lastPass; int ap = -1; uint8_t ch = 1; bool apOn = false; String apSsid, apPass; IPAddress apIp = IPAddress(192, 168, 4, 1); int stations = 0;
  int scan = WIFI_SCAN_FAILED; std::vector<wifi_ap_record_t> res; uint8_t mac[2][6]; bool macSet = false; uint32_t gen = 0; IPAddress ip, gw, mask, dns; bool stat = false; bool prom = false; wifi_promiscuous_cb_t cb = nullptr; uint32_t filter = ~0u; } W;
WiFiClass WiFi;
struct Ev { size_t id; arduino_event_id_t e; WiFiEventFuncCb cb; }; static std::vector<Ev> s_ev; static size_t s_evId = 0;
static void fire(arduino_event_id_t e, arduino_event_info_t i = {}) { auto v = s_ev; for (auto& x : v) if (x.e == ARDUINO_EVENT_MAX || x.e == e) x.cb(e, i); }
wifi_event_id_t WiFiClass::onEvent(WiFiEventFuncCb cb, arduino_event_id_t e) { s_ev.push_back({++s_evId, e, cb}); return s_evId; }
void WiFiClass::removeEvent(wifi_event_id_t id) { s_ev.erase(std::remove_if(s_ev.begin(), s_ev.end(), [&](Ev& x) { return x.id == id; }), s_ev.end()); }
static uint8_t* macOf(int i) { if (!W.macSet) { esp_read_mac(W.mac[0], ESP_MAC_WIFI_STA); esp_read_mac(W.mac[1], ESP_MAC_WIFI_SOFTAP); W.macSet = true; } return W.mac[i]; }
uint8_t simChannel() { return W.ch; }
bool simStaUp() { return W.st == WL_CONNECTED; } bool simApUp() { return W.apOn; } std::string simApSsid() { return W.apSsid.c_str(); } IPAddress simStaIp() { return W.ip; }
static const uint8_t kSta[8][6] = {{0x5E, 0x2A, 0x71, 0x0C, 0x44, 0x91}, {0xA6, 0x18, 0x3F, 0x90, 0x2D, 0x07}, {0x3E, 0x91, 0x54, 0xB2, 0x68, 0x1C}, {0xDA, 0x4C, 0x07, 0x65, 0xE3, 0x5B}, {0x72, 0xE0, 0x19, 0x8D, 0xB4, 0x36}, {0x8A, 0x33, 0xC1, 0x47, 0x5F, 0xE2}, {0x16, 0xB5, 0x6E, 0x02, 0x9A, 0x7D}, {0xF2, 0x67, 0x80, 0xDE, 0x11, 0xA8}};
void simStations(int n) { n = std::min(n, 8); while (W.stations < n) { arduino_event_info_t i = {}; memcpy(i.wifi_ap_staconnected.mac, kSta[W.stations], 6); i.wifi_ap_staconnected.aid = ++W.stations; fire(ARDUINO_EVENT_WIFI_AP_STACONNECTED, i); fire(ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED); } while (W.stations > n) { arduino_event_info_t i = {}; memcpy(i.wifi_ap_stadisconnected.mac, kSta[--W.stations], 6); fire(ARDUINO_EVENT_WIFI_AP_STADISCONNECTED, i); } }
static void linkDown() { if (W.st == WL_CONNECTED) { arduino_event_info_t i = {}; i.wifi_sta_disconnected.reason = 8; W.st = WL_DISCONNECTED; W.ip = IPAddress((uint32_t)0); W.ap = -1; W.gen++; fire(ARDUINO_EVENT_WIFI_STA_DISCONNECTED, i); simEvent("wifi", ""); } else { W.st = WL_DISCONNECTED; W.gen++; } }
static void apDown() { if (W.apOn) { simStations(0); W.apOn = false; simEvent("ap", ""); } }
bool WiFiClass::mode(wifi_mode_t m) { if (!(m & WIFI_MODE_STA)) linkDown(); if (!(m & WIFI_MODE_AP)) apDown(); W.mode = m; if (m & WIFI_MODE_STA) fire(ARDUINO_EVENT_WIFI_STA_START); return true; }
wifi_mode_t WiFiClass::getMode() { return W.mode; }
wl_status_t WiFiClass::begin() { return begin(W.lastSsid.c_str(), W.lastPass.c_str()); }
wl_status_t WiFiClass::begin(const char* s, const char* p, int32_t, const uint8_t*, bool) {
  W.mode = (wifi_mode_t)(W.mode | WIFI_MODE_STA); linkDown(); W.ssid = W.lastSsid = s ? s : ""; W.pass = W.lastPass = p ? p : ""; W.ap = -1; uint32_t g = ++W.gen;
  int best = -1; for (size_t i = 0; i < simAps.size(); i++) if (W.ssid == simAps[i].ssid && W.ssid.length()) { best = i; break; }
  if (best < 0) { simAfter(1500, [g] { if (g == W.gen) W.st = WL_NO_SSID_AVAIL; }); return W.st; }
  // Any password of legal length is accepted: this is a training toy, not a guessing game.
  bool ok = simAps[best].auth == WIFI_AUTH_OPEN || W.pass.length() >= 8 || (simAps[best].auth == WIFI_AUTH_WEP && W.pass.length() >= 5);
  if (!ok) { simAfter(2500, [g] { if (g == W.gen) W.st = WL_CONNECT_FAILED; }); return W.st; }
  simAfter(1800, [g, best] { if (g != W.gen) return; W.ap = best; W.st = WL_CONNECTED; W.ch = simAps[best].ch; if (!W.stat) { W.ip = IPAddress(192, 168, 1, 42); W.gw = IPAddress(192, 168, 1, 1); W.mask = IPAddress(255, 255, 255, 0); W.dns = W.gw; } fire(ARDUINO_EVENT_WIFI_STA_CONNECTED); fire(ARDUINO_EVENT_WIFI_STA_GOT_IP); simEvent("wifi", W.ssid.c_str()); });
  return W.st;
}
bool WiFiClass::disconnect(bool off, bool, unsigned long) { linkDown(); if (off) W.mode = (wifi_mode_t)(W.mode & ~WIFI_MODE_STA); return true; }
bool WiFiClass::reconnect() { begin(); return true; }
wl_status_t WiFiClass::status() { ::millis(); return W.st; }
uint8_t WiFiClass::waitForConnectResult(unsigned long to) { uint32_t t = ::millis(); while (W.st != WL_CONNECTED && W.st != WL_CONNECT_FAILED && W.st != WL_NO_SSID_AVAIL && ::millis() - t < to) delay(50); return W.st; }
bool WiFiClass::config(IPAddress ip, IPAddress gw, IPAddress m, IPAddress d, IPAddress) { W.stat = (uint32_t)ip != 0; if (W.stat) { W.ip = ip; W.gw = gw; W.mask = m; W.dns = (uint32_t)d ? d : gw; } return true; }
IPAddress WiFiClass::localIP() { return W.st == WL_CONNECTED ? W.ip : IPAddress((uint32_t)0); } IPAddress WiFiClass::subnetMask() { return W.st == WL_CONNECTED ? W.mask : IPAddress((uint32_t)0); } IPAddress WiFiClass::gatewayIP() { return W.st == WL_CONNECTED ? W.gw : IPAddress((uint32_t)0); } IPAddress WiFiClass::dnsIP(uint8_t) { return W.st == WL_CONNECTED ? W.dns : IPAddress((uint32_t)0); } IPAddress WiFiClass::broadcastIP() { return IPAddress(192, 168, 1, 255); }
static String macStr(const uint8_t* m) { char b[18]; snprintf(b, sizeof b, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]); return b; }
String WiFiClass::macAddress() { return macStr(macOf(0)); } uint8_t* WiFiClass::macAddress(uint8_t* m) { memcpy(m, macOf(0), 6); return m; }
int32_t WiFiClass::channel() { return W.ch; } int8_t WiFiClass::RSSI() { return W.ap >= 0 ? simAps[W.ap].rssi + (int)(esp_random() % 5) - 2 : 0; } String WiFiClass::SSID() const { return W.st == WL_CONNECTED ? W.ssid : String(); } String WiFiClass::psk() const { return W.pass; }
uint8_t* WiFiClass::BSSID(uint8_t* o) { static uint8_t b[6]; memset(b, 0, 6); if (W.ap >= 0) memcpy(b, simAps[W.ap].bssid, 6); if (o) memcpy(o, b, 6); return b; } String WiFiClass::BSSIDstr() { return macStr(BSSID()); }
static void doScan(uint8_t ch, const char* only) {
  W.res.clear();
  for (auto& a : simAps) { if (ch && a.ch != ch) continue; if (only && *only && strcmp(only, a.ssid)) continue; int r = a.rssi + (int)(esp_random() % 9) - 4; if (r < -92 || (a.rssi < -84 && esp_random() % 4 == 0)) continue;
    wifi_ap_record_t x = {}; strncpy((char*)x.ssid, a.ssid, 32); memcpy(x.bssid, a.bssid, 6); x.primary = a.ch; x.rssi = r; x.authmode = (wifi_auth_mode_t)a.auth; x.pairwise_cipher = x.group_cipher = WIFI_CIPHER_TYPE_CCMP; x.phy_11b = x.phy_11g = x.phy_11n = 1; if (a.pass && !strcmp(a.pass, "wps")) x.wps = 1; W.res.push_back(x); }
  std::sort(W.res.begin(), W.res.end(), [](const wifi_ap_record_t& a, const wifi_ap_record_t& b) { return a.rssi > b.rssi; }); W.scan = W.res.size();
}
int16_t WiFiClass::scanNetworks(bool async, bool, bool, uint32_t ms, uint8_t ch, const char* ssid, const uint8_t*) {
  if (W.mode == WIFI_MODE_NULL) W.mode = WIFI_MODE_STA; uint32_t dur = ch ? ms : std::min<uint32_t>(ms, 300) * 6; std::string only = ssid ? ssid : ""; W.scan = WIFI_SCAN_RUNNING;
  if (async) { simAfter(dur, [=] { if (W.scan == WIFI_SCAN_RUNNING) { doScan(ch, only.c_str()); fire(ARDUINO_EVENT_WIFI_SCAN_DONE); } }); return WIFI_SCAN_RUNNING; }
  delay(dur); doScan(ch, only.c_str()); return W.scan;
}
int16_t WiFiClass::scanComplete() { ::millis(); return W.scan; } void WiFiClass::scanDelete() { W.scan = WIFI_SCAN_FAILED; W.res.clear(); }
#define R(i, z) ((i) < W.res.size() ? (z) : 0)
String WiFiClass::SSID(uint8_t i) const { return i < W.res.size() ? String((const char*)W.res[i].ssid) : String(); } wifi_auth_mode_t WiFiClass::encryptionType(uint8_t i) { return i < W.res.size() ? W.res[i].authmode : WIFI_AUTH_OPEN; } int32_t WiFiClass::RSSI(uint8_t i) { return R(i, W.res[i].rssi); } int32_t WiFiClass::channel(uint8_t i) { return R(i, W.res[i].primary); }
uint8_t* WiFiClass::BSSID(uint8_t i, uint8_t* o) { if (i >= W.res.size()) return nullptr; if (o) memcpy(o, W.res[i].bssid, 6); return W.res[i].bssid; } String WiFiClass::BSSIDstr(uint8_t i) { return i < W.res.size() ? macStr(W.res[i].bssid) : String(); }
bool WiFiClass::softAP(const char* s, const char* p, int ch, int, int, bool) { W.mode = (wifi_mode_t)(W.mode | WIFI_MODE_AP); if (W.apSsid != s) simStations(0); W.apOn = true; W.apSsid = s; W.apPass = p ? p : ""; if (!simStaUp()) W.ch = ch; fire(ARDUINO_EVENT_WIFI_AP_START); simEvent("ap", s); return true; }
bool WiFiClass::softAPConfig(IPAddress ip, IPAddress, IPAddress, IPAddress, IPAddress) { W.apIp = ip; return true; } bool WiFiClass::softAPdisconnect(bool off) { apDown(); if (off) W.mode = (wifi_mode_t)(W.mode & ~WIFI_MODE_AP); return true; }
uint8_t WiFiClass::softAPgetStationNum() { return W.stations; } IPAddress WiFiClass::softAPIP() { return W.apOn ? W.apIp : IPAddress((uint32_t)0); } String WiFiClass::softAPmacAddress() { return macStr(macOf(1)); } uint8_t* WiFiClass::softAPmacAddress(uint8_t* m) { memcpy(m, macOf(1), 6); return m; } String WiFiClass::softAPSSID() const { return W.apSsid; }
bool WiFiClass::enableAP(bool e) { return mode((wifi_mode_t)(e ? W.mode | WIFI_MODE_AP : W.mode & ~WIFI_MODE_AP)); } bool WiFiClass::enableSTA(bool e) { return mode((wifi_mode_t)(e ? W.mode | WIFI_MODE_STA : W.mode & ~WIFI_MODE_STA)); }
int WiFiClass::hostByName(const char* h, IPAddress& ip) { if (ip.fromString(h)) return 1; if (!simStaUp()) { delay(30); return 0; } delay(15); return simNameLookup(h, ip); }

// ================= esp_wifi =================
extern "C" {
esp_err_t esp_wifi_init(const wifi_init_config_t*) { return ESP_OK; } esp_err_t esp_wifi_deinit(void) { return ESP_OK; }
esp_err_t esp_wifi_start(void) { if (W.mode == WIFI_MODE_NULL) W.mode = WIFI_MODE_STA; return ESP_OK; } esp_err_t esp_wifi_stop(void) { linkDown(); apDown(); W.prom = false; return ESP_OK; }
esp_err_t esp_wifi_connect(void) { WiFi.begin(); return ESP_OK; } esp_err_t esp_wifi_disconnect(void) { linkDown(); return ESP_OK; }
esp_err_t esp_wifi_set_mode(wifi_mode_t m) { WiFi.mode(m); return ESP_OK; } esp_err_t esp_wifi_get_mode(wifi_mode_t* m) { *m = W.mode; return ESP_OK; }
esp_err_t esp_wifi_set_storage(wifi_storage_t) { return ESP_OK; } esp_err_t esp_wifi_set_ps(wifi_ps_type_t) { return ESP_OK; }
esp_err_t esp_wifi_set_channel(uint8_t c, wifi_second_chan_t) { if (c < 1 || c > 14) return ESP_ERR_INVALID_ARG; if (!simStaUp()) W.ch = c; return ESP_OK; } esp_err_t esp_wifi_get_channel(uint8_t* c, wifi_second_chan_t* s) { *c = W.ch; if (s) *s = WIFI_SECOND_CHAN_NONE; return ESP_OK; }
esp_err_t esp_wifi_set_promiscuous(bool on) { W.prom = on; return ESP_OK; } esp_err_t esp_wifi_get_promiscuous(bool* on) { *on = W.prom; return ESP_OK; }
esp_err_t esp_wifi_set_promiscuous_rx_cb(wifi_promiscuous_cb_t cb) { W.cb = cb; return ESP_OK; }
esp_err_t esp_wifi_set_promiscuous_filter(const wifi_promiscuous_filter_t* f) { W.filter = f ? f->filter_mask : ~0u; return ESP_OK; } esp_err_t esp_wifi_set_promiscuous_ctrl_filter(const wifi_promiscuous_filter_t*) { return ESP_OK; }
esp_err_t esp_wifi_80211_tx(wifi_interface_t, const void* b, int n, bool) { if (n < 10) return ESP_ERR_INVALID_ARG; simWifiTx((const uint8_t*)b, n); return ESP_OK; }
esp_err_t esp_wifi_set_protocol(wifi_interface_t, uint8_t) { return ESP_OK; } esp_err_t esp_wifi_set_bandwidth(wifi_interface_t, wifi_bandwidth_t) { return ESP_OK; }
esp_err_t esp_wifi_set_mac(wifi_interface_t i, const uint8_t m[6]) { memcpy(macOf(i == WIFI_IF_AP), m, 6); return ESP_OK; } esp_err_t esp_wifi_get_mac(wifi_interface_t i, uint8_t m[6]) { memcpy(m, macOf(i == WIFI_IF_AP), 6); return ESP_OK; }
esp_err_t esp_wifi_set_max_tx_power(int8_t) { return ESP_OK; } esp_err_t esp_wifi_get_max_tx_power(int8_t* p) { *p = 78; return ESP_OK; } esp_err_t esp_wifi_set_country(const wifi_country_t*) { return ESP_OK; } esp_err_t esp_wifi_set_country_code(const char*, bool) { return ESP_OK; }
esp_err_t esp_wifi_set_config(wifi_interface_t i, wifi_config_t* c) { if (i == WIFI_IF_AP) WiFi.softAP((const char*)c->ap.ssid, (const char*)c->ap.password, c->ap.channel); else { W.lastSsid = (const char*)c->sta.ssid; W.lastPass = (const char*)c->sta.password; } return ESP_OK; }
esp_err_t esp_wifi_get_config(wifi_interface_t i, wifi_config_t* c) { memset(c, 0, sizeof *c); strncpy(i == WIFI_IF_AP ? (char*)c->ap.ssid : (char*)c->sta.ssid, i == WIFI_IF_AP ? W.apSsid.c_str() : W.lastSsid.c_str(), 31); return ESP_OK; }
esp_err_t esp_wifi_ap_get_sta_list(wifi_sta_list_t* l) { memset(l, 0, sizeof *l); l->num = W.stations; for (int i = 0; i < W.stations && i < ESP_WIFI_MAX_CONN_NUM; i++) { memcpy(l->sta[i].mac, kSta[i], 6); l->sta[i].rssi = -48 - i * 7; } return ESP_OK; }
esp_err_t esp_wifi_deauth_sta(uint16_t) { return ESP_OK; } esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t* r) { if (W.ap < 0) return ESP_FAIL; memset(r, 0, sizeof *r); auto& a = simAps[W.ap]; strncpy((char*)r->ssid, a.ssid, 32); memcpy(r->bssid, a.bssid, 6); r->primary = a.ch; r->rssi = a.rssi; r->authmode = (wifi_auth_mode_t)a.auth; return ESP_OK; }
esp_err_t esp_wifi_scan_start(const wifi_scan_config_t* c, bool block) { uint8_t ch = c ? c->channel : 0; if (block) { delay(ch ? 120 : 1500); doScan(ch, c && c->ssid ? (const char*)c->ssid : ""); } else WiFi.scanNetworks(true, true, false, 300, ch); return ESP_OK; }
esp_err_t esp_wifi_scan_stop(void) { return ESP_OK; } esp_err_t esp_wifi_scan_get_ap_num(uint16_t* n) { *n = W.res.size(); return ESP_OK; } esp_err_t esp_wifi_scan_get_ap_records(uint16_t* n, wifi_ap_record_t* r) { *n = std::min<size_t>(*n, W.res.size()); memcpy(r, W.res.data(), *n * sizeof *r); return ESP_OK; }
esp_err_t esp_wifi_set_band_mode(wifi_band_mode_t) { return ESP_OK; } esp_err_t esp_wifi_config_80211_tx_rate(wifi_interface_t, wifi_phy_rate_t) { return ESP_OK; } esp_err_t esp_wifi_config_espnow_rate(wifi_interface_t, wifi_phy_rate_t) { return ESP_OK; }
}
bool simPromOn() { return W.prom && W.cb; }
// Hand one 802.11 frame (no FCS) to the module's promiscuous callback.
void simAir(const std::string& f, int rssi) {
  if (!W.prom || !W.cb || f.empty()) return; uint8_t type = (uint8_t)f[0] >> 2 & 3; wifi_promiscuous_pkt_type_t t = type == 0 ? WIFI_PKT_MGMT : type == 1 ? WIFI_PKT_CTRL : type == 2 ? WIFI_PKT_DATA : WIFI_PKT_MISC;
  uint32_t bit = type == 0 ? WIFI_PROMIS_FILTER_MASK_MGMT : type == 1 ? WIFI_PROMIS_FILTER_MASK_CTRL : type == 2 ? WIFI_PROMIS_FILTER_MASK_DATA : WIFI_PROMIS_FILTER_MASK_MISC; if (!(W.filter & bit)) return;
  static uint8_t buf[sizeof(wifi_promiscuous_pkt_t) + 2400]; auto* p = (wifi_promiscuous_pkt_t*)buf; memset(&p->rx_ctrl, 0, sizeof p->rx_ctrl); size_t n = std::min<size_t>(f.size(), 2300);
  p->rx_ctrl.rssi = rssi; p->rx_ctrl.noise_floor = -95; p->rx_ctrl.channel = W.ch; p->rx_ctrl.sig_len = n + 4; p->rx_ctrl.timestamp = simNowUs(); memcpy(p->payload, f.data(), n); memset(p->payload + n, 0xA5, 4); W.cb(p, t);
}

// ================= lwIP / netif =================
static struct netif s_nif[2]; struct netif *netif_default = &s_nif[0], *netif_list = &s_nif[0]; struct tcp_pcb *tcp_tw_pcbs = nullptr, *tcp_active_pcbs = nullptr; struct esp_netif_obj { int i; }; static esp_netif_obj s_obj[2] = {{0}, {1}};
static std::map<uint32_t, struct eth_addr> s_arp;
extern "C" {
esp_err_t esp_netif_init(void) { return ESP_OK; } esp_netif_t* esp_netif_get_handle_from_ifkey(const char* k) { return strstr(k, "AP") ? &s_obj[1] : &s_obj[0]; }
void* esp_netif_get_netif_impl(esp_netif_t* n) { if (!n) return nullptr; auto* f = &s_nif[n->i]; IPAddress ip = n->i ? WiFi.softAPIP() : WiFi.localIP(); f->ip_addr.u_addr.ip4.addr = (uint32_t)ip; f->netmask.u_addr.ip4.addr = 0x00FFFFFF; memcpy(f->hwaddr, macOf(n->i), 6); f->hwaddr_len = 6; f->name[0] = n->i ? 'a' : 's'; return f; }
esp_err_t esp_netif_dhcps_start(esp_netif_t*) { return ESP_OK; } esp_err_t esp_netif_dhcps_stop(esp_netif_t*) { return ESP_OK; } esp_err_t esp_netif_dhcpc_start(esp_netif_t*) { return ESP_OK; } esp_err_t esp_netif_dhcpc_stop(esp_netif_t*) { return ESP_OK; }
esp_err_t esp_netif_get_ip_info(esp_netif_t* n, esp_netif_ip_info_t* i) { i->ip.addr = (uint32_t)(n->i ? WiFi.softAPIP() : WiFi.localIP()); i->netmask.addr = 0x00FFFFFF; i->gw.addr = (uint32_t)(n->i ? WiFi.softAPIP() : WiFi.gatewayIP()); return ESP_OK; } esp_err_t esp_netif_set_ip_info(esp_netif_t*, const esp_netif_ip_info_t*) { return ESP_OK; }
char* ip4addr_ntoa(const ip4_addr_t* a) { static char b[16]; snprintf(b, sizeof b, "%u.%u.%u.%u", ip4_addr1(a), ip4_addr2(a), ip4_addr3(a), ip4_addr4(a)); return b; }
err_t etharp_request(struct netif*, const ip4_addr_t* ip) { if (simStaUp()) if (SimHost* h = simHostAt(IPAddress(ip->addr))) { struct eth_addr e; memcpy(e.addr, h->mac, 6); s_arp[ip->addr] = e; } return ERR_OK; }
int etharp_find_addr(struct netif*, const ip4_addr_t* ip, struct eth_addr** e, const ip4_addr_t** r) { auto it = s_arp.find(ip->addr); if (it == s_arp.end() || !simStaUp()) return -1; *e = &it->second; if (r) *r = (const ip4_addr_t*)&it->first; return 0; }
int etharp_get_entry(size_t i, ip4_addr_t** ip, struct netif** n, struct eth_addr** e) { if (i >= s_arp.size()) return 0; auto it = s_arp.begin(); std::advance(it, i); if (ip) *ip = (ip4_addr_t*)&it->first; if (n) *n = &s_nif[0]; if (e) *e = &it->second; return 1; }
void etharp_cleanup_netif(struct netif*) { s_arp.clear(); }
}
static wifi_csi_cb_t s_csi = nullptr; static void* s_csiCtx = nullptr; static bool s_csiOn = false;
extern "C" { esp_err_t esp_wifi_set_csi(bool on) { s_csiOn = on; return ESP_OK; } esp_err_t esp_wifi_set_csi_config(const wifi_csi_config_t*) { return ESP_OK; } esp_err_t esp_wifi_set_csi_rx_cb(wifi_csi_cb_t cb, void* c) { s_csi = cb; s_csiCtx = c; return ESP_OK; } }
bool simCsiOn() { return s_csiOn && s_csi; }
void simCsi(const uint8_t mac[6], int8_t* iq, int n, int rssi) { if (!simCsiOn()) return; wifi_csi_info_t i; memset(&i, 0, sizeof i); memcpy(i.mac, mac, 6); i.rx_ctrl.rssi = rssi; i.rx_ctrl.channel = W.ch; i.buf = iq; i.len = n; s_csi(s_csiCtx, &i); }
