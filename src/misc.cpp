// Remaining peripherals: serial ports, SD card, USB, ESP-NOW, LoRa and the HAT SPI bus.
#include "ble.h"
#include "net.h"
#include "rt.h"
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>
#include <RadioLib.h>
#include <esp_now.h>
#include <esp32-hal-tinyusb.h>
#include <soc/gpio_struct.h>
#include <vfs_api.h>
#include <emscripten.h>

// ---- Serial ----
static HardwareSerial* s_uart[3]; HardwareSerial* HardwareSerial::simOn(int p) { return s_uart[p]; }
HardwareSerial Serial(0), Serial0(0), Serial1(1), Serial2(2);
EM_JS(void, js_serial, (const char* p, int n), { if (Module.onSimSerial) Module.onSimSerial(UTF8ToString(p, n)); });
void simUartTx(HardwareSerial& s, const uint8_t* d, size_t n);   // peers.cpp
void HardwareSerial::begin(unsigned long b, uint32_t, int8_t rx, int8_t tx, bool, unsigned long, uint8_t) { baud_ = b; if (rx >= 0) rxPin = rx; if (tx >= 0) txPin = tx; open_ = true; rx_.clear(); if (port_ > 0 && port_ < 3) s_uart[port_] = this; }
void HardwareSerial::end(bool) { open_ = false; if (port_ > 0 && port_ < 3 && s_uart[port_] == this) s_uart[port_] = nullptr; if (port_) rx_.clear(); }
int HardwareSerial::available() { ::millis(); return rx_.size(); } int HardwareSerial::peek() { return rx_.empty() ? -1 : rx_.front(); } int HardwareSerial::read() { if (rx_.empty()) { ::millis(); return -1; } uint8_t c = rx_.front(); rx_.pop_front(); return c; }
size_t HardwareSerial::read(uint8_t* b, size_t n) { size_t i = 0; while (i < n && !rx_.empty()) { b[i++] = rx_.front(); rx_.pop_front(); } return i; }
size_t HardwareSerial::readBytes(uint8_t* b, size_t n) { size_t i = 0; uint32_t t = ::millis(); while (i < n) { if (!rx_.empty()) { b[i++] = rx_.front(); rx_.pop_front(); t = ::millis(); } else { if (::millis() - t > getTimeout()) break; delay(1); } } return i; }
size_t HardwareSerial::write(uint8_t c) { return write(&c, 1); }
size_t HardwareSerial::write(const uint8_t* b, size_t n) { if (port_ == 0) { static std::string l; for (size_t i = 0; i < n; i++) { l += (char)b[i]; if (b[i] == '\n' || l.size() > 4000) { js_serial(l.data(), l.size()); l.clear(); } } } else simUartTx(*this, b, n); return n; }
void HardwareSerial::simFeed(const uint8_t* d, size_t n) { for (size_t i = 0; i < n; i++) rx_.push_back(d[i]); if (rx_.size() > 65536) rx_.erase(rx_.begin(), rx_.begin() + 32768); if (cb_) cb_(); }
extern "C" EMSCRIPTEN_KEEPALIVE void sim_serial(const char* s) { Serial.simFeed(s); }

// ---- SD on Emscripten's in-memory filesystem ----
SPIClass SPI(FSPI); fs::SDFS SD; fs::SDFS::SDFS() : FS(FSImplPtr(new VFSImpl())) {}
bool fs::SDFS::begin(uint8_t, SPIClass&, uint32_t, const char* mp, uint8_t, bool) { _impl->mountpoint(mp); on_ = true; return true; }

// ---- USB ----
ESPUSB USB; static bool s_usb = false; static uint64_t s_usbAt; bool ESPUSB::begin() { if (!s_usb) { s_usb = true; s_usbAt = simNowUs(); simEvent("usb", "1"); } return true; }
extern "C" { bool tud_mounted(void) { return s_usb && simNowUs() - s_usbAt > 1200000; } bool tud_ready(void) { return tud_mounted(); } }
void simHidKey(int k, int down) { char t[16]; snprintf(t, sizeof t, "%d,%d", k, down); simEvent("hidkey", t); if (simInTask()) delay(6); }
void simHidMouse(int x, int y, int w) { char t[24]; snprintf(t, sizeof t, "%d,%d,%d", x, y, w); simEvent("hidmouse", t); }
const uint8_t KeyboardLayout_de_DE[1] = {0}, KeyboardLayout_en_US[1] = {0}, KeyboardLayout_es_ES[1] = {0}, KeyboardLayout_fr_CH[1] = {0}, KeyboardLayout_fr_FR[1] = {0}, KeyboardLayout_it_IT[1] = {0}, KeyboardLayout_pt_PT[1] = {0}, KeyboardLayout_pt_BR[1] = {0}, KeyboardLayout_sv_SE[1] = {0}, KeyboardLayout_da_DK[1] = {0}, KeyboardLayout_hu_HU[1] = {0};

// ---- ESP-NOW ----
static esp_now_recv_cb_t s_rcv = nullptr; static esp_now_send_cb_t s_snd = nullptr; static std::vector<esp_now_peer_info_t> s_peers; static bool s_now = false;
void simEspNowTx(const uint8_t* to, const std::string& d);   // peers.cpp
bool simEspNowOn() { return s_now && s_rcv; }
void simEspNowRx(const uint8_t from[6], const std::string& d, int rssi) { if (!s_rcv) return; static wifi_pkt_rx_ctrl_t rc; memset(&rc, 0, sizeof rc); rc.rssi = rssi; rc.channel = simChannel(); static uint8_t src[6], dst[6]; memcpy(src, from, 6); memset(dst, 0xFF, 6); esp_now_recv_info_t i = {}; i.src_addr = src; i.des_addr = dst; i.rx_ctrl = &rc; s_rcv(&i, (const uint8_t*)d.data(), d.size()); }
extern "C" {
esp_err_t esp_now_init(void) { s_now = true; return ESP_OK; } esp_err_t esp_now_deinit(void) { s_now = false; s_rcv = nullptr; s_snd = nullptr; s_peers.clear(); return ESP_OK; }
esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t c) { s_rcv = c; return ESP_OK; } esp_err_t esp_now_unregister_recv_cb(void) { s_rcv = nullptr; return ESP_OK; } esp_err_t esp_now_register_send_cb(esp_now_send_cb_t c) { s_snd = c; return ESP_OK; } esp_err_t esp_now_unregister_send_cb(void) { s_snd = nullptr; return ESP_OK; }
esp_err_t esp_now_add_peer(const esp_now_peer_info_t* p) { if (esp_now_is_peer_exist(p->peer_addr)) return ESP_ERR_ESPNOW_EXIST; s_peers.push_back(*p); return ESP_OK; } esp_err_t esp_now_del_peer(const uint8_t* a) { s_peers.erase(std::remove_if(s_peers.begin(), s_peers.end(), [&](esp_now_peer_info_t& p) { return !memcmp(p.peer_addr, a, 6); }), s_peers.end()); return ESP_OK; } esp_err_t esp_now_mod_peer(const esp_now_peer_info_t*) { return ESP_OK; }
bool esp_now_is_peer_exist(const uint8_t* a) { for (auto& p : s_peers) if (!memcmp(p.peer_addr, a, 6)) return true; return false; } esp_err_t esp_now_set_pmk(const uint8_t*) { return ESP_OK; } esp_err_t esp_now_set_peer_rate_config(const uint8_t*, esp_now_rate_config_t*) { return ESP_OK; }
esp_err_t esp_now_send(const uint8_t* a, const uint8_t* d, size_t n) { if (!s_now) return ESP_ERR_ESPNOW_NOT_INIT; uint8_t to[6]; if (a) memcpy(to, a, 6); else memset(to, 0xFF, 6); std::string s((const char*)d, n), t((char*)to, 6); simAfter(3, [=] { if (s_snd) { esp_now_send_info_t i = {}; s_snd(&i, ESP_NOW_SEND_SUCCESS); } simEspNowTx((const uint8_t*)t.data(), s); }); return ESP_OK; }
}

// ---- GPIO registers (IR LED carrier keying) ----
gpio_dev_t GPIO;

// ---- LoRa ----
static SX1262* s_lora = nullptr; void simLoraTx(float mhz, uint8_t sync, const std::string& d);
SX1262* simLora() { return s_lora; } SX1262::SX1262(Module*) { s_lora = this; } SX1262::~SX1262() { if (s_lora == this) s_lora = nullptr; }
int16_t SX1262::transmit(uint8_t* d, size_t n, uint8_t) { delay(40 + n); simLoraTx(freq, sync, std::string((char*)d, n)); return 0; }
