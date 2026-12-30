#pragma once
// Simulated BLE stack: scanning, GATT client and GATT server against the fake
// devices declared in src/world_ble.cpp. API shape follows arduino-esp32 3.3 (NimBLE).
#include <Arduino.h>
#include <map>
#include <string>
#include <vector>
#include <functional>
#include "sdkconfig.h"
#include "host/ble_hs.h"

typedef enum { ESP_PWR_LVL_N12, ESP_PWR_LVL_N9, ESP_PWR_LVL_N6, ESP_PWR_LVL_N3, ESP_PWR_LVL_N0, ESP_PWR_LVL_P3, ESP_PWR_LVL_P6, ESP_PWR_LVL_P9, ESP_PWR_LVL_P12, ESP_PWR_LVL_P15, ESP_PWR_LVL_P18, ESP_PWR_LVL_P20 } esp_power_level_t;
typedef enum { ESP_BLE_PWR_TYPE_DEFAULT, ESP_BLE_PWR_TYPE_ADV, ESP_BLE_PWR_TYPE_SCAN } esp_ble_power_type_t;
#define ESP_LE_AUTH_NO_BOND 0
#define ESP_LE_AUTH_BOND 1
#define ESP_LE_AUTH_REQ_MITM 4
#define ESP_LE_AUTH_REQ_SC_BOND 9
#define ESP_LE_AUTH_REQ_SC_MITM_BOND 13
#define ESP_IO_CAP_OUT 0
#define ESP_IO_CAP_IO 1
#define ESP_IO_CAP_IN 2
#define ESP_IO_CAP_NONE 3
#define ESP_IO_CAP_KBDISP 4
#define ESP_BLE_ENC_KEY_MASK 1
#define ESP_BLE_ID_KEY_MASK 2
#define ESP_BLE_ADV_FLAG_LIMIT_DISC 1
#define ESP_BLE_ADV_FLAG_GEN_DISC 2
#define ESP_BLE_ADV_FLAG_BREDR_NOT_SPT 4

class BLEUUID {
 public:
  BLEUUID() {}
  BLEUUID(const char* s) : BLEUUID(String(s)) {}
  BLEUUID(String s);
  BLEUUID(uint16_t u) : v_(true), bits_(16), u_(u) {}
  BLEUUID(uint32_t u) : v_(true), bits_(32), u_(u) {}
  BLEUUID(const uint8_t* le, size_t n, bool msbFirst);
  uint8_t bitSize() const { return bits_; }
  bool equals(const BLEUUID& o) const { return v_ == o.v_ && !memcmp(full().data(), o.full().data(), 16); }
  bool operator==(const BLEUUID& o) const { return equals(o); }
  bool operator!=(const BLEUUID& o) const { return !equals(o); }
  BLEUUID to128() const; BLEUUID to16() const { return *this; }
  String toString() const;
  uint16_t u16() const { return (uint16_t)u_; }
  std::vector<uint8_t> full() const;          // 16 bytes, big endian
 private:
  bool v_ = false; uint8_t bits_ = 0; uint32_t u_ = 0; uint8_t b_[16] = {0};
};

class BLEAddress {
 public:
  BLEAddress() {}
  BLEAddress(const uint8_t a[6], uint8_t type = 0) : type_(type) { memcpy(a_, a, 6); }
  BLEAddress(uint8_t a[6], uint8_t type = 0) : type_(type) { memcpy(a_, a, 6); }
  BLEAddress(const String& s, uint8_t type = 0);
  BLEAddress(const char* s, uint8_t type = 0) : BLEAddress(String(s), type) {}
  BLEAddress(ble_addr_t a) : type_(a.type) { for (int i = 0; i < 6; i++) a_[i] = a.val[5 - i]; }
  bool equals(const BLEAddress& o) const { return !memcmp(a_, o.a_, 6); }
  bool operator==(const BLEAddress& o) const { return equals(o); }
  bool operator!=(const BLEAddress& o) const { return !equals(o); }
  bool operator<(const BLEAddress& o) const { return memcmp(a_, o.a_, 6) < 0; }
  uint8_t* getNative() { return a_; }
  const uint8_t* getNative() const { return a_; }
  uint8_t getType() const { return type_; }
  String toString() const;
 private:
  uint8_t a_[6] = {0}; uint8_t type_ = 0;
};

class BLEScan;
class BLEAdvertisedDevice {
 public:
  BLEAdvertisedDevice() {}
  BLEAddress getAddress() { return addr_; }
  uint8_t getAddressType() { return addr_.getType(); }
  int getRSSI() { return rssi_; }
  String getName() { return name_; }
  String getManufacturerData() { return mfg_; }
  uint16_t getAppearance() { return app_; }
  int8_t getTXPower() { return tx_; }
  String getServiceData(int i = 0) { return i < (int)sd_.size() ? sd_[i] : String(); }
  BLEUUID getServiceDataUUID(int i = 0) { return i < (int)sdu_.size() ? sdu_[i] : BLEUUID(); }
  BLEUUID getServiceUUID(int i = 0) { return i < (int)su_.size() ? su_[i] : BLEUUID(); }
  int getServiceDataCount() { return sd_.size(); }
  int getServiceDataUUIDCount() { return sdu_.size(); }
  int getServiceUUIDCount() { return su_.size(); }
  uint8_t* getPayload() { return pl_.data(); }
  size_t getPayloadLength() { return pl_.size(); }
  uint8_t getAdvType() { return 0; }
  bool isLegacyAdvertisement() { return true; } bool isScannable() { return true; } bool isConnectable() { return conn_; }
  bool isAdvertisingService(BLEUUID u) { for (auto& s : su_) if (s == u) return true; return false; }
  bool haveAppearance() { return app_ != 0; } bool haveManufacturerData() { return mfg_.length() > 0; } bool haveName() { return name_.length() > 0; }
  bool haveRSSI() { return true; } bool haveServiceData() { return !sd_.empty(); } bool haveServiceUUID() { return !su_.empty(); } bool haveTXPower() { return haveTx_; }
  String toString() { return "Name: " + name_ + ", Address: " + addr_.toString(); }
  void simSet(const uint8_t mac[6], uint8_t type, int rssi, const std::vector<uint8_t>& pl, bool conn);
 private:
  BLEAddress addr_; int rssi_ = 0; bool conn_ = false, haveTx_ = false; int8_t tx_ = 0; uint16_t app_ = 0; String name_, mfg_;
  std::vector<uint8_t> pl_; std::vector<String> sd_; std::vector<BLEUUID> sdu_, su_;
};
class BLEAdvertisedDeviceCallbacks { public: virtual ~BLEAdvertisedDeviceCallbacks() {} virtual void onResult(BLEAdvertisedDevice d) = 0; };
class BLEScanResults { public: void dump() {} int getCount() { return v.size(); } BLEAdvertisedDevice getDevice(uint32_t i) { return i < v.size() ? v[i] : BLEAdvertisedDevice(); } std::vector<BLEAdvertisedDevice> v; };
class BLEScan {
 public:
  void setActiveScan(bool) {} void setInterval(uint16_t) {} void setWindow(uint16_t) {}
  void setAdvertisedDeviceCallbacks(BLEAdvertisedDeviceCallbacks* cb, bool dup = false, bool = true) { cb_ = cb; dup_ = dup; }
  bool start(uint32_t sec, void (*done)(BLEScanResults), bool cont = false);
  BLEScanResults* start(uint32_t sec, bool cont = false);
  bool stop(); void erase(BLEAddress) {} BLEScanResults* getResults() { return &res_; } void clearResults();
  bool isScanning() { return on_; } void setDuplicateFilter(bool) {} void clearDuplicateCache() {}
  void simPump();
 private:
  BLEAdvertisedDeviceCallbacks* cb_ = nullptr; bool dup_ = false, on_ = false; uint32_t until_ = 0; void (*done_)(BLEScanResults) = nullptr;
  BLEScanResults res_; std::map<std::string, uint32_t> next_; std::map<std::string, int> seen_;
};

class BLEAdvertisementData {
 public:
  void setAppearance(uint16_t a); void setCompleteServices(BLEUUID u); void setPartialServices(BLEUUID u); void setFlags(uint8_t f);
  void setManufacturerData(String d); void setName(String n); void setShortName(String n); void setServiceData(BLEUUID u, String d);
  void setPreferredParams(uint16_t, uint16_t) {} void addTxPower() {} void addData(String d) { p_ += d; } void addData(char* d, size_t n) { p_ += String(d, n); }
  String getPayload() { return p_; } void clear() { p_ = ""; }
 private: String p_;
};
class BLEAdvertising {
 public:
  void addServiceUUID(BLEUUID) {} void addServiceUUID(const char*) {} bool removeServiceUUID(BLEUUID) { return true; }
  bool start(uint32_t dur = 0, void (*)(BLEAdvertising*) = nullptr); bool stop(); void reset() {}
  void setAppearance(uint16_t) {} void setAdvertisementType(uint8_t) {} void setMaxInterval(uint16_t) {} void setMinInterval(uint16_t) {}
  bool setAdvertisementData(BLEAdvertisementData& d) { adv = d.getPayload(); return true; } bool setScanResponseData(BLEAdvertisementData& d) { return true; }
  void setScanFilter(bool, bool) {} void setMinPreferred(uint16_t) {} void setMaxPreferred(uint16_t) {} void setScanResponse(bool) {} void setName(String n) { name = n; }
  void addTxPower() {} bool isAdvertising() { return on; }
  bool on = false; String adv, name;
};

class BLECharacteristic; class BLEServer; class BLEService;
class BLEDescriptor { public: BLEDescriptor(const char* u, uint16_t = 100) : u_(u) {} BLEDescriptor(BLEUUID u, uint16_t = 100) : u_(u) {} virtual ~BLEDescriptor() {} void setValue(const uint8_t*, size_t) {} void setValue(String) {} void setAccessPermissions(uint8_t) {} BLEUUID getUUID() { return u_; } private: BLEUUID u_; };
class BLE2902 : public BLEDescriptor { public: BLE2902() : BLEDescriptor((uint16_t)0x2902) {} void setNotifications(bool) {} void setIndications(bool) {} bool getNotifications() { return true; } bool getIndications() { return true; } };
class BLECharacteristicCallbacks {
 public:
  typedef enum { SUCCESS_INDICATE, SUCCESS_NOTIFY, ERROR_INDICATE_DISABLED, ERROR_NOTIFY_DISABLED, ERROR_GATT, ERROR_NO_CLIENT, ERROR_NO_SUBSCRIBER, ERROR_INDICATE_TIMEOUT, ERROR_INDICATE_FAILURE } Status;
  virtual ~BLECharacteristicCallbacks() {}
  virtual void onRead(BLECharacteristic*) {} virtual void onRead(BLECharacteristic* c, ble_gap_conn_desc*) { onRead(c); }
  virtual void onWrite(BLECharacteristic*) {} virtual void onWrite(BLECharacteristic* c, ble_gap_conn_desc*) { onWrite(c); }
  virtual void onNotify(BLECharacteristic*) {} virtual void onStatus(BLECharacteristic*, Status, uint32_t) {}
  virtual void onSubscribe(BLECharacteristic*, ble_gap_conn_desc*, uint16_t) {}
};
class BLECharacteristic {
 public:
  static const uint32_t PROPERTY_READ = 1, PROPERTY_WRITE = 2, PROPERTY_NOTIFY = 4, PROPERTY_BROADCAST = 8, PROPERTY_INDICATE = 16, PROPERTY_WRITE_NR = 32, PROPERTY_READ_ENC = 64, PROPERTY_WRITE_ENC = 128;
  BLECharacteristic(BLEUUID u, uint32_t p = 0) : uuid(u), props(p) {} virtual ~BLECharacteristic() {}
  void addDescriptor(BLEDescriptor*) {} void setCallbacks(BLECharacteristicCallbacks* c) { cb = c; } BLEUUID getUUID() { return uuid; } uint16_t getHandle() { return 1; }
  String getValue() { return value; } uint8_t* getData() { return (uint8_t*)value.c_str(); } size_t getLength() { return value.length(); }
  void setValue(const uint8_t* d, size_t n) { value = String((const char*)d, n); } void setValue(uint8_t* d, size_t n) { value = String((const char*)d, n); } void setValue(String v) { value = v; } void setValue(const char* v) { value = v; }
  void setValue(uint16_t& v) { setValue((uint8_t*)&v, 2); } void setValue(uint32_t& v) { setValue((uint8_t*)&v, 4); }
  void notify(bool = true) {} void indicate() {} void setAccessPermissions(uint16_t) {} void setReadProperty(bool) {} void setWriteProperty(bool) {} void setNotifyProperty(bool) {}
  BLEUUID uuid; uint32_t props; String value; BLECharacteristicCallbacks* cb = nullptr;
};
class BLEService {
 public:
  BLEService(BLEUUID u) : uuid(u) {}
  BLECharacteristic* createCharacteristic(BLEUUID u, uint32_t p) { auto* c = new BLECharacteristic(u, p); ch.push_back(c); return c; }
  BLECharacteristic* createCharacteristic(const char* u, uint32_t p) { return createCharacteristic(BLEUUID(u), p); }
  void addCharacteristic(BLECharacteristic* c) { ch.push_back(c); } void start() {} bool startService() { return true; } void stop() {} BLEUUID getUUID() { return uuid; }
  BLECharacteristic* getCharacteristic(BLEUUID u) { for (auto* c : ch) if (c->uuid == u) return c; return nullptr; }
  BLEUUID uuid; std::vector<BLECharacteristic*> ch;
};
class BLEServerCallbacks {
 public:
  virtual ~BLEServerCallbacks() {}
  virtual void onConnect(BLEServer*) {} virtual void onConnect(BLEServer*, ble_gap_conn_desc*) {}
  virtual void onDisconnect(BLEServer*) {} virtual void onDisconnect(BLEServer*, ble_gap_conn_desc*) {}
  virtual void onMtuChanged(BLEServer*, ble_gap_conn_desc*, uint16_t) {}
};
class BLEServer {
 public:
  uint32_t getConnectedCount() { return conns; } BLEService* createService(const char* u) { return createService(BLEUUID(u)); }
  BLEService* createService(BLEUUID u, uint32_t = 15, uint8_t = 0) { auto* s = new BLEService(u); svcs.push_back(s); return s; }
  BLEAdvertising* getAdvertising(); void setCallbacks(BLEServerCallbacks* c) { cb = c; } void startAdvertising() { getAdvertising()->start(); } void start() {}
  void removeService(BLEService*) {} void advertiseOnDisconnect(bool) {} uint16_t getConnId() { return 0; } void disconnect(uint16_t, uint8_t = 0) { simDisconnect(); }
  uint16_t getPeerMTU(uint16_t) { return 247; } void updateConnParams(uint16_t, uint16_t, uint16_t, uint16_t, uint16_t) {}
  void simConnect(const uint8_t mac[6]); void simDisconnect();
  uint32_t conns = 0; BLEServerCallbacks* cb = nullptr; std::vector<BLEService*> svcs; ble_gap_conn_desc desc{};
};

class BLERemoteDescriptor { public: BLEUUID getUUID() { return u; } String readValue() { return v; } bool writeValue(uint8_t*, size_t, bool = false) { return true; } BLEUUID u; String v; };
class BLERemoteCharacteristic; class BLERemoteService; class BLEClient; struct SimGattPeer;
typedef std::function<void(BLERemoteCharacteristic*, uint8_t*, size_t, bool)> notify_callback;
class BLERemoteCharacteristic {
 public:
  bool canBroadcast() { return props & 1; } bool canRead() { return props & 2; } bool canWriteNoResponse() { return props & 4; } bool canWrite() { return props & 8; } bool canNotify() { return props & 16; } bool canIndicate() { return props & 32; }
  BLERemoteDescriptor* getDescriptor(BLEUUID u) { return u == BLEUUID((uint16_t)0x2902) && (props & 48) ? &d2902 : nullptr; } std::map<std::string, BLERemoteDescriptor*>* getDescriptors() { return &desc; }
  BLERemoteService* getRemoteService() { return svc; } uint16_t getHandle() { return handle; } BLEUUID getUUID() { return uuid; }
  String readValue(); uint8_t readUInt8() { String v = readValue(); return v.length() ? v[0] : 0; }
  void registerForNotify(notify_callback cb, bool = true, bool = true) { ncb = cb; } bool subscribe(bool = true, notify_callback cb = nullptr, bool = true) { ncb = cb; return true; } bool unsubscribe(bool = true) { ncb = nullptr; return true; }
  bool writeValue(uint8_t* d, size_t n, bool resp = false); bool writeValue(const uint8_t* d, size_t n, bool r = false) { return writeValue((uint8_t*)d, n, r); }
  bool writeValue(String v, bool r = false) { return writeValue((uint8_t*)v.c_str(), v.length(), r); } bool writeValue(uint8_t v, bool r = false) { return writeValue(&v, 1, r); }
  void setAuth(uint8_t) {} String toString() { return uuid.toString(); }
  void simNotify(const uint8_t* d, size_t n) { if (ncb) ncb(this, (uint8_t*)d, n, true); }
  BLEUUID uuid; uint8_t props = 0; uint16_t handle = 0; String value; BLERemoteService* svc = nullptr; notify_callback ncb; BLERemoteDescriptor d2902; std::map<std::string, BLERemoteDescriptor*> desc;
};
class BLERemoteService {
 public:
  BLERemoteCharacteristic* getCharacteristic(const char* u) { return getCharacteristic(BLEUUID(u)); } BLERemoteCharacteristic* getCharacteristic(uint16_t u) { return getCharacteristic(BLEUUID(u)); }
  BLERemoteCharacteristic* getCharacteristic(BLEUUID u) { for (auto& c : chars) if (c.second->uuid == u) return c.second; return nullptr; }
  std::map<std::string, BLERemoteCharacteristic*>* getCharacteristics() { return &chars; } std::map<uint16_t, BLERemoteCharacteristic*>* getCharacteristicsByHandle() { return &byHandle; }
  BLEClient* getClient() { return client; } uint16_t getHandle() { return handle; } BLEUUID getUUID() { return uuid; } String toString() { return uuid.toString(); }
  BLEUUID uuid; uint16_t handle = 0; BLEClient* client = nullptr; std::map<std::string, BLERemoteCharacteristic*> chars; std::map<uint16_t, BLERemoteCharacteristic*> byHandle;
};
class BLEClientCallbacks { public: virtual ~BLEClientCallbacks() {} virtual void onConnect(BLEClient*) {} virtual void onDisconnect(BLEClient*) {} };
class BLEClient {
 public:
  ~BLEClient(); bool connect(BLEAdvertisedDevice* d) { return connect(d->getAddress(), d->getAddressType()); } bool connectTimeout(BLEAdvertisedDevice* d, uint32_t = 0) { return connect(d); }
  bool connect(BLEAddress a, uint8_t type = 0xFF, uint32_t to = 0); bool secureConnection() { return on; } int disconnect(uint8_t = 0x13);
  BLEAddress getPeerAddress() { return peer; } int getRssi() { return -55; } std::map<std::string, BLERemoteService*>* getServices() { return &svcs; }
  BLERemoteService* getService(const char* u) { return getService(BLEUUID(u)); } BLERemoteService* getService(BLEUUID u) { for (auto& s : svcs) if (s.second->uuid == u) return s.second; return nullptr; }
  bool isConnected() { return on; } void setClientCallbacks(BLEClientCallbacks* c) { cb = c; } uint16_t getConnId() { return 0; } uint16_t getMTU() { return 247; } bool setMTU(uint16_t) { return true; } bool updateConnParams(uint16_t, uint16_t, uint16_t, uint16_t) { return true; }
  bool on = false; BLEAddress peer; BLEClientCallbacks* cb = nullptr; std::map<std::string, BLERemoteService*> svcs; int dev = -1;
};

class BLESecurityCallbacks {
 public:
  virtual ~BLESecurityCallbacks() {}
  virtual uint32_t onPassKeyRequest() { return 0; } virtual void onPassKeyNotify(uint32_t) {} virtual bool onSecurityRequest() { return true; } virtual bool onConfirmPIN(uint32_t) { return true; } virtual bool onConfirmPin(uint32_t) { return true; }
  virtual void onAuthenticationComplete(ble_gap_conn_desc*) {}
};
class BLESecurity { public: static void setAuthenticationMode(uint8_t) {} static void setAuthenticationMode(bool, bool, bool) {} static void setCapability(uint8_t) {} static void setInitEncryptionKey(uint8_t) {} static void setRespEncryptionKey(uint8_t) {} static void setKeySize(uint8_t = 16) {} static void setStaticPIN(uint32_t) {} static void setPassKey(bool, uint32_t = 0) {} static bool startSecurity(uint16_t) { return true; } static void setForceAuthentication(bool) {} };

enum class BLEStack { BLUEDROID, NIMBLE, UNKNOWN };
class BLEDevice {
 public:
  static void init(String name); static void deinit(bool = false); static bool getInitialized(); static BLEStack getBLEStack() { return BLEStack::NIMBLE; }
  static BLEClient* createClient(); static BLEServer* createServer(); static BLEServer* getServer(); static BLEAddress getAddress(); static BLEScan* getScan(); static BLEAdvertising* getAdvertising();
  static void startAdvertising() { getAdvertising()->start(); } static void stopAdvertising() { getAdvertising()->stop(); }
  static void setPower(esp_power_level_t, esp_ble_power_type_t = ESP_BLE_PWR_TYPE_DEFAULT) {} static int setMTU(uint16_t) { return 0; } static uint16_t getMTU() { return 247; } static void setSecurityCallbacks(BLESecurityCallbacks* c) { sec = c; }
  static bool setOwnAddrType(uint8_t) { return true; } static bool setOwnAddr(BLEAddress) { return true; } static bool setOwnAddr(uint8_t*) { return true; } static void whiteListAdd(BLEAddress) {}
  static String getDeviceName() { return name; } static BLESecurityCallbacks* sec; static String name;
};
