#pragma once
#include "Arduino.h"
#include "esp_wifi.h"
#include "WiFiType.h"
#include "WiFiClient.h"
#include "WiFiServer.h"
#include "WiFiUdp.h"
#include "esp_netif.h"
#include <functional>
#include <vector>
typedef enum { ARDUINO_EVENT_NONE, ARDUINO_EVENT_WIFI_READY = 100, ARDUINO_EVENT_WIFI_SCAN_DONE, ARDUINO_EVENT_WIFI_STA_START, ARDUINO_EVENT_WIFI_STA_STOP, ARDUINO_EVENT_WIFI_STA_CONNECTED, ARDUINO_EVENT_WIFI_STA_DISCONNECTED, ARDUINO_EVENT_WIFI_STA_GOT_IP, ARDUINO_EVENT_WIFI_STA_LOST_IP, ARDUINO_EVENT_WIFI_AP_START, ARDUINO_EVENT_WIFI_AP_STOP, ARDUINO_EVENT_WIFI_AP_STACONNECTED, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED, ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED, ARDUINO_EVENT_MAX = 255 } arduino_event_id_t;
typedef union { wifi_event_ap_staconnected_t wifi_ap_staconnected; wifi_event_ap_stadisconnected_t wifi_ap_stadisconnected; wifi_event_sta_disconnected_t wifi_sta_disconnected; } arduino_event_info_t;
typedef size_t network_event_handle_t; typedef size_t wifi_event_handle_t; typedef size_t wifi_event_id_t;
typedef enum { WIFI_POWER_21dBm = 84, WIFI_POWER_20_5dBm = 82, WIFI_POWER_20dBm = 80, WIFI_POWER_19_5dBm = 78, WIFI_POWER_15dBm = 60, WIFI_POWER_11dBm = 44, WIFI_POWER_8_5dBm = 34, WIFI_POWER_2dBm = 8 } wifi_power_t;
typedef std::function<void(arduino_event_id_t, arduino_event_info_t)> WiFiEventFuncCb; typedef void (*WiFiEventSysCb)(arduino_event_id_t, arduino_event_info_t); typedef void (*WiFiEventCb)(arduino_event_id_t);
class WiFiClass {
 public:
  bool mode(wifi_mode_t m); wifi_mode_t getMode(); bool setSleep(bool) { return true; } bool setSleep(wifi_ps_type_t) { return true; } bool getSleep() { return false; } bool setTxPower(wifi_power_t) { return true; } wifi_power_t getTxPower() { return WIFI_POWER_19_5dBm; }
  wl_status_t begin(const char* ssid, const char* pass = nullptr, int32_t ch = 0, const uint8_t* bssid = nullptr, bool connect = true); wl_status_t begin(const String& s, const String& p = String(), int32_t ch = 0, const uint8_t* b = nullptr, bool c = true) { return begin(s.c_str(), p.c_str(), ch, b, c); } wl_status_t begin();
  bool disconnect(bool off = false, bool erase = false, unsigned long to = 0); bool reconnect(); bool isConnected() { return status() == WL_CONNECTED; } wl_status_t status(); uint8_t waitForConnectResult(unsigned long to = 60000);
  bool config(IPAddress ip, IPAddress gw, IPAddress mask, IPAddress d1 = (uint32_t)0, IPAddress d2 = (uint32_t)0); bool setAutoReconnect(bool) { return true; } bool getAutoReconnect() { return true; } bool persistent(bool) { return true; } bool setHostname(const char*) { return true; } const char* getHostname() { return "esp32s3"; }
  IPAddress localIP(); IPAddress subnetMask(); IPAddress gatewayIP(); IPAddress dnsIP(uint8_t = 0); IPAddress broadcastIP(); String macAddress(); uint8_t* macAddress(uint8_t* m); int32_t channel(); int8_t RSSI(); String SSID() const; String psk() const; uint8_t* BSSID(uint8_t* = nullptr); String BSSIDstr();
  int16_t scanNetworks(bool async = false, bool hidden = false, bool passive = false, uint32_t ms = 300, uint8_t ch = 0, const char* ssid = nullptr, const uint8_t* bssid = nullptr); int16_t scanComplete(); void scanDelete(); String SSID(uint8_t i) const; wifi_auth_mode_t encryptionType(uint8_t i); int32_t RSSI(uint8_t i); uint8_t* BSSID(uint8_t i, uint8_t* = nullptr); String BSSIDstr(uint8_t i); int32_t channel(uint8_t i); void setScanMethod(int) {} void setSortMethod(int) {}
  bool softAP(const char* ssid, const char* pass = nullptr, int ch = 1, int hidden = 0, int maxc = 4, bool ftm = false); bool softAP(const String& s, const String& p = String(), int ch = 1, int h = 0, int m = 4, bool f = false) { return softAP(s.c_str(), p.c_str(), ch, h, m, f); }
  bool softAPConfig(IPAddress ip, IPAddress gw, IPAddress mask, IPAddress = (uint32_t)0, IPAddress = (uint32_t)0); bool softAPdisconnect(bool off = false); uint8_t softAPgetStationNum(); IPAddress softAPIP(); IPAddress softAPSubnetMask() { return IPAddress(255, 255, 255, 0); } String softAPmacAddress(); uint8_t* softAPmacAddress(uint8_t* m); String softAPSSID() const; bool enableAP(bool e); bool enableSTA(bool e);
  int hostByName(const char* h, IPAddress& ip); int hostByName(const char* h, IPAddress& ip, bool) { return hostByName(h, ip); }
  wifi_event_id_t onEvent(WiFiEventFuncCb cb, arduino_event_id_t id = ARDUINO_EVENT_MAX); void removeEvent(wifi_event_id_t id); void removeEvent(WiFiEventCb, arduino_event_id_t = ARDUINO_EVENT_MAX) {}
};
extern WiFiClass WiFi;
