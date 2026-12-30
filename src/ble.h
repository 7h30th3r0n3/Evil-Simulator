#pragma once
#include <stdint.h>
#include <functional>
#include <string>
#include <vector>
class BLERemoteCharacteristic;
struct SimChr { std::string uuid; uint8_t props; std::string value; std::function<void(BLERemoteCharacteristic*, const std::string&)> onWrite; };   // props: 2 read, 4 write-nr, 8 write, 16 notify
struct SimSvc { std::string uuid; std::vector<SimChr> chars; };
struct SimBle { uint8_t mac[6]; uint8_t type; int rssi; std::string adv; uint32_t every; std::vector<SimSvc> gatt; uint32_t next = 0; bool hidden = false; };
extern std::vector<SimBle> simBle;
std::string advName(const char* n); std::string advFlags(); std::string advMfg(uint16_t cid, const std::string& d); std::string adv16(uint16_t u); std::string advSd16(uint16_t u, const std::string& d); std::string adv128(const char* uuid); std::string hex(const char* h);
