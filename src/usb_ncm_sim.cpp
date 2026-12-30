// Replaces usb_ncm.cpp (TinyUSB + lwIP glue): the "victim PC" plugged on USB gets a lease at once.
#include <core/usb_ncm.h>
#include "rt.h"
#include <lwip/netif.h>
namespace evil { namespace usbncm {
static bool s_up = false; static uint32_t s_leases = 0; static struct netif s_n;
bool begin(uint32_t ip, uint32_t, bool) { s_up = true; s_n.ip_addr.u_addr.ip4.addr = ip; simEvent("usb", "ncm"); return true; } bool active() { return s_up; } struct netif* gadgetNetif() { return s_up ? &s_n : nullptr; } void setDefault(bool) {} struct netif* defaultToWifi() { return netif_default; }
void dhcpStart(uint32_t, uint32_t, const char*) { simAfter(2500, [] { s_leases++; }); } void dhcpStop() {} uint32_t dhcpLeases() { return s_leases; }
} }
