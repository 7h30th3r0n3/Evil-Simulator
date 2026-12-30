#pragma once
// Simulated IP network. Services and victims are plain callbacks; nothing leaves the page.
#include <Arduino.h>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>
class NetworkUDP; class NetworkServer;
struct SimConn : std::enable_shared_from_this<SimConn> {
  struct Chunk { uint64_t at; std::string d; bool fin; };
  std::deque<Chunk> pend; std::string rx; bool open = true;       // bytes travelling to the firmware
  IPAddress rip, lip; uint16_t rport = 0, lport = 0; std::string host; bool tls = false;
  std::string in;                                                  // bytes the firmware sent, not yet consumed
  std::function<void(SimConn&)> onData; std::function<void(SimConn&)> onClose;
  std::weak_ptr<SimConn> peer;                                     // loopback (firmware talking to itself)
  uint64_t lastAt = 0;
  void send(const std::string& d, uint32_t delayMs = 4); void fin(uint32_t delayMs = 4); void pump();
  void fromFirmware(const uint8_t* d, size_t n); void close();
};
typedef std::shared_ptr<SimConn> ConnP;
struct SimHttpReq { std::string method, path, body, head, host; std::string header(const char* n) const; };
std::string httpResp(int code, const std::string& type, const std::string& body, const std::string& extra = "");
// Parse complete HTTP requests out of c.in and answer them.
void httpServe(SimConn& c, const std::function<std::string(SimConn&, const SimHttpReq&)>& h);

struct SimHost { uint8_t last; uint8_t mac[6]; const char* name; std::vector<uint16_t> ports; };
extern std::vector<SimHost> simHosts;
SimHost* simHostAt(IPAddress ip);
bool simStaUp(); bool simApUp(); std::string simApSsid(); IPAddress simStaIp();
void simService(SimConn& c);                       // world: attach behaviour to a freshly opened connection
bool simNameLookup(const char* host, IPAddress& ip);
ConnP simDial(uint16_t port, IPAddress from);       // a victim connects to a server the firmware runs
bool simUdpIn(uint16_t port, IPAddress from, uint16_t fromPort, const std::string& d);   // datagram to the firmware
void simUdpOut(NetworkUDP& s, IPAddress to, uint16_t port, const std::string& d);         // world: firmware sent one
bool simListening(uint16_t port); bool simUdpBound(uint16_t port);
void simStations(int n);                            // devices joined to our access point
void simWifiTx(const uint8_t* f, int n); void simPromTick();   // world: raw 802.11
struct SimAp { const char* ssid; uint8_t bssid[6]; uint8_t ch; int8_t rssi; uint8_t auth; const char* pass; };
extern std::vector<SimAp> simAps;
uint8_t simChannel();
