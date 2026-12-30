// What the fictional hosts answer, and what fictional victims do to our servers.
#include "net.h"
#include "rt.h"
#include <WiFi.h>
#include <WiFiUdp.h>
void simServices(SimConn& c, SimHost* h) {
  c.onData = [](SimConn& c) { httpServe(c, [](SimConn& c, const SimHttpReq& r) { return httpResp(200, "text/html", "<html><head><title>" + r.host + "</title></head><body><h1>It works</h1><a href=\"/login\">Login</a></body></html>", "Server: nginx/1.24.0\r\n"); }); };
}
void simUdpOut(NetworkUDP&, IPAddress, uint16_t, const std::string&) {}
void simVictims() {}
