// Devices on the other end of the wires: GNSS receiver, ESP32-C5, shell target, SPI chips.
#include "net.h"
#include "rt.h"
#include <Arduino.h>
#include <SPI.h>
#include <cmath>
void simUartTx(HardwareSerial&, const uint8_t*, size_t) {}
void simEspNowTx(const uint8_t*, const std::string&) {}
void simLoraTx(float, uint8_t, const std::string&) {}
static void gps() {
  if (!(Serial2.simOpen() && Serial2.rxPin == 15) && !(Serial1.simOpen() && Serial1.rxPin == 15)) return;
  HardwareSerial& s = Serial2.simOpen() && Serial2.rxPin == 15 ? Serial2 : Serial1; if (s.baudRate() != 115200) return;
  double t = simNowUs() / 1e6, lat = 48.8556 + 0.0011 * sin(t / 90), lon = 2.2986 + 0.0016 * cos(t / 90); time_t now = time(nullptr); struct tm g; gmtime_r(&now, &g);
  auto out = [&](std::string b) { uint8_t x = 0; for (char c : b) x ^= c; char k[8]; snprintf(k, sizeof k, "*%02X\r\n", x); b = "$" + b + k; s.simFeed((const uint8_t*)b.data(), b.size()); };
  auto dm = [](double v, int w) { v = fabs(v); int d = v; char b[24]; snprintf(b, sizeof b, w == 2 ? "%02d%08.5f" : "%03d%08.5f", d, (v - d) * 60); return std::string(b); }; char b[128];
  snprintf(b, sizeof b, "GNRMC,%02d%02d%02d.00,A,%s,N,%s,E,2.4,084.4,%02d%02d%02d,,,A", g.tm_hour, g.tm_min, g.tm_sec, dm(lat, 2).c_str(), dm(lon, 3).c_str(), g.tm_mday, g.tm_mon + 1, g.tm_year % 100); out(b);
  snprintf(b, sizeof b, "GNGGA,%02d%02d%02d.00,%s,N,%s,E,1,11,0.9,38.2,M,47.0,M,,", g.tm_hour, g.tm_min, g.tm_sec, dm(lat, 2).c_str(), dm(lon, 3).c_str()); out(b);
}
void simPeersBegin() { simEvery(1000, gps); }
extern "C" { void simPinWritten(uint8_t, uint8_t) {} int simPinRead(uint8_t p) { return simPins[p]; } }
uint8_t SPIClass::transfer(uint8_t) { return 0xFF; }
