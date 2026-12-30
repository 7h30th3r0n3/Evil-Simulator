// What the fictional hosts and the fictional internet answer.
#include "cam_frames.h"
#include "net.h"
#include "ntlm.h"
#include "rt.h"
#include <WiFi.h>
#include <WiFiUdp.h>
#include <map>
#include <stdio.h>
typedef const std::string S;
extern std::string simModuleName; void simSmbServe(SimConn& c, int last); bool simVictimUdp(NetworkUDP& s, IPAddress to, uint16_t port, S& d);
static bool has(S& s, const char* x) { return s.find(x) != std::string::npos; } static bool pre(S& s, const char* x) { return s.rfind(x, 0) == 0; }
static std::string low(std::string s) { for (auto& c : s) c = tolower(c); return s; }
static std::string page(S& title, S& body) { return "<!doctype html><html><head><title>" + title + "</title></head><body><h1>" + title + "</h1>" + body + "</body></html>"; }
static std::string html(S& t, S& b, S& srv, int code = 200) { return httpResp(code, "text/html", page(t, b), "Server: " + srv + "\r\n"); }
static std::string between(S& s, S& a, S& b) { size_t p = s.find(a); if (p == std::string::npos) return ""; p += a.size(); return s.substr(p, s.find(b, p) - p); }
static bool basic(const SimHttpReq& r, S& cred) { return r.header("Authorization") == "Basic " + b64(cred); }
static std::string need(S& realm, S& srv) { return httpResp(401, "text/html", "<html><body>401 Unauthorized</body></html>", "Server: " + srv + "\r\nWWW-Authenticate: Basic realm=\"" + realm + "\"\r\n"); }
static void http(SimConn& c, std::function<std::string(SimConn&, const SimHttpReq&)> h) {
  c.onData = [h](SimConn& c) { httpServe(c, [&](SimConn& c, const SimHttpReq& r) { std::string o = h(c, r); if (r.method == "HEAD") { size_t e = o.find("\r\n\r\n"); if (e != std::string::npos) o.resize(e + 4); } return o; }); };
}
// ---- motion JPEG ----
static void frame(std::weak_ptr<SimConn> w, bool shop, int i) {
  auto c = w.lock(); if (!c || !c->open) return; if (c->rx.size() + c->pend.size() * 6000 < 40000) { auto& f = (shop ? cam_shop : cam_garage)[i % 8]; c->send("--frame\r\nContent-Type: image/jpeg\r\nContent-Length: " + std::to_string(f.n) + "\r\n\r\n" + std::string((const char*)f.p, f.n) + "\r\n", 2); i++; }
  simAfter(200, [w, shop, i] { frame(w, shop, i); });
}
static std::string mjpeg(SimConn& c, bool shop) { std::weak_ptr<SimConn> w = c.weak_from_this(); simAfter(60, [w, shop] { frame(w, shop, 0); }); c.send("HTTP/1.1 200 OK\r\nContent-Type: multipart/x-mixed-replace; boundary=frame\r\nCache-Control: no-cache\r\n\r\n", 10); return ""; }
static void rtsp(SimConn& c, S& server, S& openPath, S& authPath) {
  c.onData = [=](SimConn& c) { size_t e; while ((e = c.in.find("\r\n\r\n")) != std::string::npos) { std::string q = c.in.substr(0, e + 2); c.in.erase(0, e + 4); std::string seq = between(q, "CSeq: ", "\r\n"), url = between(q, " ", " "), path; size_t k = url.find('/', 7); if (k != std::string::npos) path = url.substr(k);
    std::string h = "\r\nCSeq: " + seq + "\r\nServer: " + server + "\r\n"; if (pre(q, "OPTIONS")) c.send("RTSP/1.0 200 OK" + h + "Public: OPTIONS, DESCRIBE, SETUP, TEARDOWN, PLAY, PAUSE\r\n\r\n"); else if (path == openPath) { std::string sdp = "v=0\r\no=- 0 0 IN IP4 0.0.0.0\r\ns=Simulated camera\r\nm=video 0 RTP/AVP 96\r\na=rtpmap:96 H264/90000\r\n"; c.send("RTSP/1.0 200 OK" + h + "Content-Type: application/sdp\r\nContent-Length: " + std::to_string(sdp.size()) + "\r\n\r\n" + sdp); }
    else if (path == authPath) c.send("RTSP/1.0 401 Unauthorized" + h + "WWW-Authenticate: Basic realm=\"camera\"\r\n\r\n"); else c.send("RTSP/1.0 404 Not Found" + h + "\r\n"); } };
}
// ---- router: web page and UPnP port mappings ----
struct Map { std::string ext, proto, cli, port, desc; }; static std::vector<Map> s_maps = {{"51820", "UDP", "192.168.1.10", "51820", "vpn"}, {"8080", "TCP", "192.168.1.50", "80", "web"}, {"32400", "TCP", "192.168.1.35", "32400", "media"}};
static std::string soap(S& act, S& in) { return httpResp(200, "text/xml", "<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\"><s:Body><u:" + act + "Response xmlns:u=\"urn:schemas-upnp-org:service:WANIPConnection:1\">" + in + "</u:" + act + "Response></s:Body></s:Envelope>"); }
static std::string fault(int c, S& d) { return httpResp(500, "text/xml", "<?xml version=\"1.0\"?><s:Envelope><s:Body><s:Fault><faultstring>UPnPError</faultstring><detail><UPnPError><errorCode>" + std::to_string(c) + "</errorCode><errorDescription>" + d + "</errorDescription></UPnPError></detail></s:Fault></s:Body></s:Envelope>"); }
static std::string igd(const SimHttpReq& r) {
  if (r.method == "GET") return httpResp(200, "text/xml", "<?xml version=\"1.0\"?><root xmlns=\"urn:schemas-upnp-org:device-1-0\"><device><deviceType>urn:schemas-upnp-org:device:InternetGatewayDevice:1</deviceType><friendlyName>Lab Gateway</friendlyName><serviceList><service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><serviceId>urn:upnp-org:serviceId:WANIPConn1</serviceId><controlURL>/ctl/IPConn</controlURL></service></serviceList></device></root>");
  auto t = [&](const char* n) { return between(r.body, std::string("<") + n + ">", std::string("</") + n + ">"); }; S& b = r.body;
  if (has(b, "GetExternalIPAddress")) return soap("GetExternalIPAddress", "<NewExternalIPAddress>203.0.113.77</NewExternalIPAddress>");
  if (has(b, "GetGenericPortMappingEntry")) { size_t i = atoi(t("NewPortMappingIndex").c_str()); if (i >= s_maps.size()) return fault(713, "SpecifiedArrayIndexInvalid"); auto& m = s_maps[i]; return soap("GetGenericPortMappingEntry", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + m.ext + "</NewExternalPort><NewProtocol>" + m.proto + "</NewProtocol><NewInternalPort>" + m.port + "</NewInternalPort><NewInternalClient>" + m.cli + "</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>" + m.desc + "</NewPortMappingDescription><NewLeaseDuration>0</NewLeaseDuration>"); }
  if (has(b, "AddPortMapping")) { for (auto& m : s_maps) if (m.ext == t("NewExternalPort")) return fault(718, "ConflictInMappingEntry"); s_maps.push_back({t("NewExternalPort"), t("NewProtocol"), t("NewInternalClient"), t("NewInternalPort"), t("NewPortMappingDescription")}); simEvent("lan", ("Gateway now forwards port " + s_maps.back().ext + " to " + s_maps.back().cli + ":" + s_maps.back().port).c_str()); return soap("AddPortMapping", ""); }
  if (has(b, "DeletePortMapping")) { for (size_t i = 0; i < s_maps.size(); i++) if (s_maps[i].ext == t("NewExternalPort")) { s_maps.erase(s_maps.begin() + i); return soap("DeletePortMapping", ""); } return fault(714, "NoSuchEntryInArray"); }
  return fault(401, "Invalid Action");
}
// ---- domain controller: LDAP with the long-form lengths Active Directory uses ----
static std::string ber(int tag, S& v) { std::string o; o += (char)tag; o += (char)0x84; for (int i = 3; i >= 0; i--) o += (char)(v.size() >> 8 * i); return o + v; }
typedef std::vector<std::pair<std::string, std::string>> Attrs;
static std::string entry(int id, S& dn, const Attrs& a) { std::string l; for (auto& x : a) l += ber(0x30, ber(4, x.first) + ber(0x31, ber(4, x.second))); return ber(0x30, ber(2, std::string(1, (char)id)) + ber(0x64, ber(4, dn) + ber(0x30, l))); }
static const std::string DN = "DC=corp,DC=example";
static std::vector<Attrs> directory(S& q) {
  std::vector<Attrs> v; auto user = [&](const char* cn, const char* sam, const char* grp, const char* uac, const char* desc, const char* spn = "") { v.push_back({{"cn", cn}, {"name", cn}, {"sAMAccountName", sam}, {"memberOf", std::string("CN=") + grp + ",CN=Users," + DN}, {"primaryGroupID", "513"}, {"whenCreated", "20240311091500.0Z"}, {"whenChanged", "20250602120411.0Z"}, {"lastLogon", "133933410220000000"}, {"userAccountControl", uac}, {"pwdLastSet", "133612002110000000"}, {"description", desc}, {"servicePrincipalName", spn}}); };
  if (has(q, "person")) { user("Administrator", "Administrator", "Domain Admins", "66048", "Built-in account"); user("Guest", "Guest", "Guests", "66082", "Disabled"); user("krbtgt", "krbtgt", "Denied RODC", "514", "Key Distribution Center"); user("Julie Martin", "j.martin", "Accounting", "512", "Accounting"); user("Sam Durand", "s.durand", "IT Support", "512", "IT"); user("Ana Lopez", "a.lopez", "Sales", "512", "Sales"); user("Help Desk", "helpdesk", "IT Support", "66048", "Shared account, temp password Welcome1"); user("svc-backup", "svc-backup", "Backup Operators", "4260352", "Backup service", "backup/nas-lab.corp.example"); user("svc-sql", "svc-sql", "Domain Users", "66048", "SQL service", "MSSQLSvc/db01.corp.example:1433"); }
  else if (has(q, "computer")) { auto pc = [&](const char* n, const char* os, const char* ver, const char* d) { v.push_back({{"cn", n}, {"sAMAccountName", std::string(n) + "$"}, {"dNSHostName", low(n) + ".corp.example"}, {"operatingSystem", os}, {"operatingSystemVersion", ver}, {"lastLogon", "133933410220000000"}, {"userAccountControl", "4096"}, {"whenCreated", "20240311091500.0Z"}, {"description", d}}); }; pc("DC01", "Windows Server 2022 Standard", "10.0 (20348)", "Domain controller"); pc("DESKTOP-WIN11", "Windows 11 Pro", "10.0 (22631)", "Reception"); pc("LAPTOP-JM", "Windows 11 Pro", "10.0 (22631)", "Julie Martin"); pc("OLD-SCAN", "Windows 7 Professional", "6.1 (7601)", "Scanner room, do not reboot"); }
  else if (has(q, "groupPolicyContainer")) { for (const char* n : {"Default Domain Policy", "Default Domain Controllers Policy", "Map drives"}) v.push_back({{"displayName", n}, {"name", "{31B2F340-016D-11D2-945F-00C04FB984F9}"}, {"distinguishedName", "CN=Policies,CN=System," + DN}, {"gPCFileSysPath", "\\\\corp.example\\sysvol\\corp.example\\Policies"}, {"whenCreated", "20240311091500.0Z"}, {"whenChanged", "20250602120411.0Z"}, {"versionNumber", "3"}}); }
  else if (has(q, "group")) { for (auto g : std::initializer_list<std::pair<const char*, const char*>>{{"Domain Admins", "Administrator"}, {"Domain Users", "Julie Martin"}, {"IT Support", "Sam Durand"}, {"Backup Operators", "svc-backup"}, {"Accounting", "Julie Martin"}}) v.push_back({{"cn", g.first}, {"sAMAccountName", g.first}, {"member", std::string("CN=") + g.second + ",CN=Users," + DN}, {"description", "Simulated group"}, {"whenCreated", "20240311091500.0Z"}, {"whenChanged", "20250602120411.0Z"}}); }
  else if (has(q, "trustedDomain")) v.push_back({{"trustPartner", "partner.example"}, {"trustDirection", "3"}, {"trustType", "2"}});
  else if (has(q, "domain")) v.push_back({{"distinguishedName", DN}, {"lockoutObservationWindow", "-18000000000"}, {"lockoutDuration", "-18000000000"}, {"lockoutThreshold", "5"}, {"maxPwdAge", "-36288000000000"}, {"minPwdAge", "-864000000000"}, {"minPwdLength", "7"}, {"pwdHistoryLength", "24"}, {"pwdProperties", "1"}, {"ms-DS-MachineAccountQuota", "10"}});
  return v;
}
static void ldap(SimConn& c) {
  c.onData = [](SimConn& c) {
    std::string q = c.in; c.in.clear(); if (q.size() < 7) return; size_t p = 1; p += (q[1] & 0x80) ? 1 + (q[1] & 0x7f) : 1; int id = q[p + 2]; int op = (uint8_t)q[p + 3]; auto done = [&](S& ctl) { return ber(0x30, ber(2, std::string(1, (char)id)) + ber(0x65, ber(10, std::string(1, '\0')) + ber(4, "") + ber(4, "")) + ctl); };
    if (op == 0x60) { c.send(ber(0x30, ber(2, std::string(1, (char)id)) + ber(0x61, ber(10, std::string(1, '\0')) + ber(4, "") + ber(4, "")))); return; }
    if (op != 0x63) return; if (has(q, "defaultNamingContext")) { c.send(entry(id, "", {{"defaultNamingContext", DN}}) + done("")); return; }
    // the paging cookie is the index of the next entry
    std::string flt = q.substr(0, q.find("1.2.840.113556.1.4.319")); auto v = directory(flt); size_t at = 0, o = q.find("1.2.840.113556.1.4.319"); if (o != std::string::npos && q.size() && q.back() >= 1 && (uint8_t)q[q.size() - 2] == 1) at = (uint8_t)q.back(); std::string r; size_t i = at; for (; i < v.size() && i < at + 5; i++) r += entry(id, "CN=x," + DN, v[i]);
    std::string ck = i < v.size() ? std::string(1, (char)i) : ""; r += done(ber(0xA0, ber(0x30, ber(4, "1.2.840.113556.1.4.319") + ber(4, ber(0x30, ber(2, std::string(1, '\0')) + ber(4, ck)))))); c.send(r, 20); };
}
// ---- television: DIAL and Cast v2 ----
static struct { double vol = 0.35; bool mute = false; std::string app; } s_tv;
static std::string castMsg(S& src, S& dst, S& ns, S& pl) { auto len = [](size_t n) { std::string o; do { char b = n & 0x7F; n >>= 7; if (n) b |= 0x80; o += b; } while (n); return o; }; std::string m = std::string("\x08\0", 2); auto f = [&](char t, S& v) { m += t; m += len(v.size()); m += v; }; f(0x12, src); f(0x1A, dst); f(0x22, ns); m += std::string("\x28\0", 2); f(0x32, pl); std::string h; for (int i = 3; i >= 0; i--) h += (char)(m.size() >> 8 * i); return h + m; }
static void cast(SimConn& c) {
  c.onData = [](SimConn& c) { while (c.in.size() >= 4) { size_t n = (uint8_t)c.in[2] << 8 | (uint8_t)c.in[3]; if (c.in.size() < 4 + n) return; std::string m = c.in.substr(4, n); c.in.erase(0, 4 + n); const char* R = "urn:x-cast:com.google.cast.receiver"; std::string req = between(m, "\"requestId\":", "}"); if (req.empty()) req = "0";
    if (has(m, "\"LAUNCH\"")) { s_tv.app = "YouTube"; simEvent("lan", "TV-SALON opens YouTube"); } if (has(m, "\"STOP\"")) { s_tv.app = ""; simEvent("lan", "TV-SALON goes back to its home screen"); } if (has(m, "SET_VOLUME")) { if (has(m, "\"level\":")) { s_tv.vol = atof(between(m, "\"level\":", "}").c_str()); s_tv.mute = false; } if (has(m, "\"muted\":")) s_tv.mute = has(m, "\"muted\":true"); char b[48]; snprintf(b, sizeof b, "TV-SALON volume %d%%%s", (int)(s_tv.vol * 100 + .5), s_tv.mute ? " (muted)" : ""); simEvent("lan", b); }
    if (has(m, "LAUNCH") || has(m, "GET_STATUS") || has(m, "SET_VOLUME") || has(m, "\"STOP\"")) { char v[64]; snprintf(v, sizeof v, "{\"level\":%.3f,\"muted\":%s}", s_tv.vol, s_tv.mute ? "true" : "false"); c.send(castMsg("receiver-0", "sender-0", R, "{\"type\":\"RECEIVER_STATUS\",\"requestId\":" + req + ",\"status\":{\"applications\":[" + (s_tv.app.empty() ? "" : std::string("{\"appId\":\"233637DE\",\"displayName\":\"YouTube\",\"transportId\":\"sim-transport-1\"}")) + "],\"volume\":" + v + "}}"), 60); }
    if (has(m, "getMdxSessionStatus")) c.send(castMsg("sim-transport-1", "sender-0", "urn:x-cast:com.google.youtube.mdx", "{\"type\":\"mdxSessionStatus\",\"data\":{\"screenId\":\"simulatedscreen0001\"}}"), 120); } };
}
static std::string dial(const SimHttpReq& r, S& who) {
  if (pre(r.path, "/ssdp") || pre(r.path, "/dd.xml")) return httpResp(200, "text/xml", "<?xml version=\"1.0\"?><root><device><friendlyName>" + who + "</friendlyName><modelName>Simulated TV</modelName></device></root>", "Application-URL: http://192.168.1.35:8008/apps/\r\n");
  if (pre(r.path, "/apps/")) { std::string app = r.path.substr(6); app = app.substr(0, app.find('/')); if (r.method == "POST") { s_tv.app = app; simEvent("lan", (who + " opens " + app + (r.body.empty() ? "" : " (" + r.body.substr(0, 60) + ")")).c_str()); return httpResp(201, "text/plain", "", "Location: http://192.168.1.35:8008/apps/" + app + "/run\r\n"); } if (r.method == "DELETE") { s_tv.app = ""; simEvent("lan", (who + " closes " + app).c_str()); return httpResp(200, "text/plain", ""); } return httpResp(200, "text/xml", "<service><name>" + app + "</name><state>stopped</state></service>"); }
  if (pre(r.path, "/keypress/") || pre(r.path, "/launch/")) { simEvent("lan", (who + " receives " + r.path.substr(1, 60)).c_str()); return httpResp(200, "text/plain", ""); } return httpResp(404, "text/plain", "");
}
// ---- the fictional internet ----
static void llm(SimConn& c, const SimHttpReq& r) {
  std::string p = low(between(r.body, "\"prompt\":\"", "\",\"stream\"")), a = "I am a canned answer inside the simulator, not a real language model. On a real device this screen streams the reply of the LLM server set in config.txt (llm_host). ";
  if (has(p, "hello") || has(p, "hi") || has(p, "bonjour")) a = "Hello! " + a; if (has(p, "evil")) a += "Evil-M5Project turns small M5Stack devices into a portable security lab. "; a += "Only test what you are allowed to test.";
  c.send("HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson\r\nConnection: close\r\n\r\n", 300); size_t i = 0; while (i < a.size()) { size_t e = a.find(' ', i); e = e == std::string::npos ? a.size() : e + 1; c.send("{\"response\":\"" + a.substr(i, e - i) + "\",\"done\":false}\n", 0); c.lastAt += 70000; i = e; } c.send("{\"response\":\"\",\"done\":true}\n", 40); c.fin(5);
}
static std::string urlDec(S& s) { std::string o; for (size_t i = 0; i < s.size(); i++) if (s[i] == '%' && i + 2 < s.size()) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else o += s[i]; return o; }
static std::string site(S& host, const SimHttpReq& r) {
  std::string p = r.path.substr(0, r.path.find('?')); if (p == "/robots.txt") return httpResp(200, "text/plain", "User-agent: *\nDisallow: /admin\nDisallow: /backup\n", "Server: nginx/1.24.0\r\n");
  if (p == "/" || p == "/index.html") return html(host, "<p>Simulated web site.</p><a href=\"/login\">Login</a> <a href=\"/about\">About</a> <a href=\"/blog/\">Blog</a> <a href=\"/contact.html\">Contact</a><img src=\"/img/logo.png\">", "nginx/1.24.0");
  for (const char* x : {"/login", "/about", "/blog", "/blog/", "/contact.html", "/admin", "/img/logo.png", "/sitemap.xml", "/api", "/backup"}) if (p == x) return html(host + p, "<p>Simulated page.</p><a href=\"/\">Home</a> <a href=\"/blog/first-post\">Post</a>", "nginx/1.24.0"); if (p == "/blog/first-post") return html("First post", "<a href=\"/blog/\">Back</a>", "nginx/1.24.0"); return html("404 Not Found", "", "nginx/1.24.0", 404);
}
static void internet(SimConn& c) {
  if (c.rport != 80 && c.rport != 443 && c.rport != 8080 && c.rport != 81 && c.rport != 8081) {   // the operator's end of the reverse tunnel
    std::weak_ptr<SimConn> w = c.weak_from_this(); for (int i = 0; i < 40; i++) simAfter(1500 + i * 9000, [w, i] { auto c = w.lock(); if (!c || !c->open) return; const char* p[] = {"/", "/monitor-status", "/evil-menu"}; simEvent("lan", (std::string("Remote operator opens ") + p[i % 3] + " through the tunnel").c_str()); c->send(std::string("GET ") + p[i % 3] + " HTTP/1.1\r\nHost: tunnel.example\r\nConnection: close\r\n\r\n"); });
    c.onData = [](SimConn& c) { c.in.clear(); }; return; }
  http(c, [](SimConn& c, const SimHttpReq& r) -> std::string {
    std::string h = r.header("Host"); if (h.empty()) h = c.host; h = h.substr(0, h.find(':')); S& p = r.path;
    if (has(p, "generate_204") || has(p, "gen_204")) return "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    if (has(r.body, "\"prompt\":")) { llm(c, r); return ""; }
    if (has(r.header("Accept"), "multipart")) return mjpeg(c, has(low(h + p), "shop") || (h.size() & 1));
    if (has(h, "youtube.com")) { if (has(p, "get_lounge_token")) return httpResp(200, "application/json", "{\"screens\":[{\"screenId\":\"simulatedscreen0001\",\"loungeToken\":\"simulated-token\"}]}"); if (has(r.body, "setPlaylist")) simEvent("lan", ("TV-SALON plays video " + between(r.body + "&", "videoId=", "&")).c_str()); else if (has(r.body, "req0__sc=")) simEvent("lan", ("TV-SALON: " + between(r.body + "&", "req0__sc=", "&")).c_str()); return httpResp(200, "text/plain", "[[0,[\"c\",\"simsid\",\"\",8]],[1,[\"S\",\"simgsession\"]]]"); }
    if (has(h, "wigle.net")) return httpResp(200, "application/json", "{\"success\":true,\"results\":{\"transids\":[{\"file\":\"simulated.csv\"}]}}");
    if (has(h, "ipinfo.io")) return httpResp(200, "application/json", "{\"city\":\"Exampleville\",\"country\":\"ZZ\"}");
    if (has(h, "raw.githubusercontent.com")) {   // the download feature gets back the files already on the simulated card
      std::string f; size_t k = p.find("SD-Card-File/"); if (k != std::string::npos) f = "/sd/evil/" + urlDec(p.substr(k + 13)); FILE* fp = fopen(f.c_str(), "rb"); std::string d; if (fp) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, fp)) > 0) d.append(b, n); fclose(fp); } else d = "simulated file\n"; std::string o = httpResp(200, "application/octet-stream", d); size_t q = o.find("Connection: close"); o.replace(q, 17, "Connection: keep-alive"); return o; }
    if (has(h, "discord")) return "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    if (h == "203.0.113.25" || has(h, "cam")) { if (p == "/") return html("IP Camera", "Network camera web page", "IP Webcam Server"); }
    return site(h, r); });
}
// ---- every LAN host, by port ----
void simSshBanner(SimConn& c) { c.send("SSH-2.0-OpenSSH_9.2p1 Debian-2+deb12u3\r\n", 20); }
void simServices(SimConn& c, SimHost* h) {
  if (!h) { internet(c); return; } int l = h->last; uint16_t p = c.rport; std::string name = h->name;
  if (p == 22) { simSshBanner(c); return; }
  if (p == 21) { c.send("220 NAS-LAB FTP server ready.\r\n", 20); c.onData = [](SimConn& c) { bool u = has(c.in, "USER"); c.in.clear(); c.send(u ? "331 Password required.\r\n" : "530 Login incorrect.\r\n"); }; return; }
  if (p == 23) { c.send("\r\nraspberrypi login: ", 20); c.onData = [](SimConn& c) { c.in.clear(); c.send("Password: "); }; return; }
  if (p == 445 || p == 139) { extern bool simHasSmb(int); if (simHasSmb(l)) simSmbServe(c, l); return; }
  if (p == 389) { ldap(c); return; }
  if (p == 9100) { auto job = std::make_shared<std::string>(); auto show = [job](SimConn&) { if (job->empty()) return; std::string t; for (char ch : *job) if (t.size() < 90) t += ch >= 32 ? ch : ' '; simEvent("lan", ("PRINTER-2F prints: " + t).c_str()); job->clear(); }; c.onData = [job](SimConn& c) { *job += c.in; c.in.clear(); }; c.onClose = show; return; }
  if (p == 554) { if (l == 25) rtsp(c, "Hikvision RTSP Server", "", "/Streaming/Channels/101"); else rtsp(c, "Hipcam RealServer/V1.0", "/live", "/11"); return; }
  if (p == 8009) { cast(c); return; } if (l == 36 || (l == 35 && p != 8009)) { std::string who = l == 36 ? "ROKU-BEDROOM" : "TV-SALON"; http(c, [who](SimConn&, const SimHttpReq& r) { return dial(r, who); }); return; }
  if (l == 1 && (p == 5000 || p == 1900)) { http(c, [](SimConn&, const SimHttpReq& r) { return igd(r); }); return; }
  if (p != 80 && p != 443 && p != 8080 && p != 8000 && p != 5000 && p != 631 && p != 5985) return;   // open, silent
  http(c, [l, p, name](SimConn& c, const SimHttpReq& r) -> std::string {
    std::string q = r.path.substr(0, r.path.find('?'));
    switch (l) {
      case 1: if (q == "/" || q == "/login" || q == "/login.html") return html("Lab Gateway", "<form action=/login>Admin password <input type=password name=p></form><a href=\"/status\">Status</a>", "lighttpd/1.4.69"); if (q == "/status") return html("Status", "WAN 203.0.113.77", "lighttpd/1.4.69"); break;
      case 10: if (q == "/" || q == "/login") return html("NAS-LAB", "<a href=\"/login\">Sign in</a> <a href=\"/public/\">public</a>", "nginx"); if (q == "/public/") return html("Index of /public", "<a href=\"welcome.txt\">welcome.txt</a>", "nginx"); break;
      case 12: if (q == "/") return html("PRINTER-2F - Embedded Web Server", "Toner 62% <a href=\"/supplies\">Supplies</a>", "HP HTTP Server"); if (q == "/supplies") return html("Supplies", "Black 62%", "HP HTTP Server"); break;
      case 25: { S sv = "Hikvision-Webs"; if (q == "/ISAPI/System/deviceInfo") return httpResp(200, "application/xml", "<?xml version=\"1.0\"?><DeviceInfo><deviceName>CAM-FRONT</deviceName><model>DS-2CD2032-SIM</model><firmwareVersion>V5.3.0</firmwareVersion></DeviceInfo>", "Server: " + sv + "\r\n"); if (q == "/" || q == "/login" || q == "/doc/page/login.asp" || q == "/ISAPI/Streaming/channels/102/httpPreview" || q == "/admin") { if (!basic(r, "admin:12345")) return need("CAM-FRONT", sv); if (has(q, "httpPreview")) return mjpeg(c, true); return html("CAM-FRONT", "Live view", sv); } break; }
      case 26: { S sv = "IP Webcam Server 0.4"; if (q == "/video" || q == "/stream" || q == "/mjpeg" || q == "/video.mjpg" || (p == 8080 && q == "/")) return mjpeg(c, false); if (q == "/" || q == "/index.html") return html("CAM-GARAGE network camera", "<a href=\"http://192.168.1.26:8080/video\">Video stream</a>", sv); if (q == "/admin" || q == "/login") { if (!basic(r, "admin:admin")) return need("CAM-GARAGE", sv); return html("Settings", "", sv); } break; }
      case 40: if (q == "/" || q == "/admin") return html("PBX Administration", "<a href=\"/admin\">Admin</a>", "Apache/2.4.57 (Debian)"); break;
      case 50: if (p == 8080 && q == "/") return html("Node-RED", "", "Express"); return site("raspberrypi", r);
      case 77: if (q == "/") return html("ESP-SENSOR", "Temperature 21.4 C, humidity 48 %", "ESP32 WebServer"); break;
    }
    return httpResp(404, "text/html", page("404 Not Found", "")); });
}

// ================= datagrams the firmware sends =================
static IPAddress lan(int l) { return IPAddress(192, 168, 1, l); }
static void answer(NetworkUDP& s, IPAddress from, uint16_t port, S& d, uint32_t ms) { s.simFeed(from, port, std::vector<uint8_t>(d.begin(), d.end()), ms); }
static std::string s_poolFor; static int s_pool = 0; static std::map<std::string, int> s_lease;
static void dhcpServer(NetworkUDP& s, S& d) {
  if (d.size() < 243) return; if (s_poolFor != simModuleName) { s_poolFor = simModuleName; s_pool = 0; s_lease.clear(); } int type = 0; for (size_t i = 240; i + 2 < d.size() && (uint8_t)d[i] != 255;) { if (!d[i]) { i++; continue; } if (d[i] == 53) type = d[i + 2]; i += 2 + (uint8_t)d[i + 1]; }
  const int FREE = 48; std::string mac = d.substr(28, 6); int ip = 0; auto it = s_lease.find(mac); if (it != s_lease.end()) ip = it->second; else if (type == 1 && s_pool < FREE) { ip = 100 + s_pool++; s_lease[mac] = ip; if (s_pool == FREE) simEvent("lan", "Gateway: DHCP pool exhausted, no address left"); }
  bool nak = !ip && simModuleName == "Network Hijacking"; if (!ip && !nak) return;   // most routers go silent; this one refuses, so the chained attack can move on
  std::string r = d.substr(0, 240); r[0] = 2; r.replace(16, 4, std::string("\xC0\xA8\1", 3) + (char)ip); r.replace(20, 4, std::string("\xC0\xA8\1\1", 4)); r += std::string("\x35\1", 2) + (char)(nak ? 6 : type == 1 ? 2 : 5) + std::string("\x36\4\xC0\xA8\1\1\1\4\xFF\xFF\xFF\0\3\4\xC0\xA8\1\1\6\4\xC0\xA8\1\1\x33\4\0\1\x51\x80\xFF", 31); answer(s, lan(1), 67, r, 12);
}
static int s_sipCalls = 0;
static void sip(NetworkUDP& s, IPAddress to, S& d) {
  if (to[3] != 40 || !pre(to.toString().c_str(), "192.168.1.")) return; std::string line = d.substr(0, d.find("\r\n")), m = line.substr(0, line.find(' ')), ext = between(line, "sip:", "@"), code = "200 OK"; auto hd = [&](const char* n) { return std::string(n) + ": " + between(d, std::string("\r\n") + n + ": ", "\r\n") + "\r\n"; }; static const char* known[] = {"100", "101", "102", "200", "201", "700", "operator", "reception", "voicemail"}; bool ok = false; for (auto k : known) ok |= ext == k;
  if (m == "INVITE") { code = ok ? "401 Unauthorized" : "404 Not Found"; if (ok && has(simModuleName, "Ring")) code = "180 Ringing"; if (ok && (s_sipCalls++ % 6) == 0) simEvent("lan", ("PBX: call to extension " + ext).c_str()); } else if (m == "REGISTER") code = "401 Unauthorized"; else if (m == "MESSAGE") { code = ok ? "202 Accepted" : "404 Not Found"; size_t b = d.find("\r\n\r\n"); if (ok && b != std::string::npos) simEvent("lan", ("Phone " + ext + " shows: " + d.substr(b + 4, 80)).c_str()); }
  answer(s, to, 5060, "SIP/2.0 " + code + "\r\n" + hd("Via") + hd("From") + hd("To") + hd("Call-ID") + hd("CSeq") + "Server: Simulated PBX 18\r\nContent-Length: 0\r\n\r\n", 18);
}
static void ssdp(NetworkUDP& s, S& d) {
  std::string st = between(d, "\nST:", "\r\n"); while (!st.empty() && st[0] == ' ') st.erase(0, 1); bool all = has(st, "ssdp:all") || has(st, "rootdevice"); auto re = [&](int h, S& loc, S& type, S& srv, int ms) { answer(s, lan(h), 1900, "HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=1800\r\nEXT:\r\nLOCATION: " + loc + "\r\nSERVER: " + srv + "\r\nST: " + type + "\r\nUSN: uuid:simulated-" + std::to_string(h) + "::" + type + "\r\n\r\n", ms); };
  if (all || has(st, "InternetGatewayDevice") || has(st, "WANIPConnection")) re(1, "http://192.168.1.1:5000/rootDesc.xml", all ? "urn:schemas-upnp-org:device:InternetGatewayDevice:1" : st, "Linux/5.15 UPnP/1.1 MiniUPnPd/2.3", 60);
  if (all || has(st, "dial")) re(35, "http://192.168.1.35:8008/ssdp/device-desc.xml", "urn:dial-multiscreen-org:service:dial:1", "Linux/4.9 UPnP/1.0 SimTV/1.0", 110); if (all || has(st, "roku")) re(36, "http://192.168.1.36:8060/", "roku:ecp", "Roku/9.3.0 UPnP/1.0 Roku/9.3.0", 140);
}
static void snmp(NetworkUDP& s, IPAddress to, S& d) {
  if (to != lan(12)) return; size_t o = d.find("\x06"), e = 0; for (size_t i = 0; i + 1 < d.size(); i++) if (d[i] == 6 && i + 2 + (uint8_t)d[i + 1] + 2 == d.size()) { o = i; e = i + 2 + (uint8_t)d[i + 1]; } if (!e) return; std::string oid = d.substr(o, e - o), v; auto tlv = [](int t, S& x) { std::string r; r += (char)t; r += (char)x.size(); return r + x; };
  if (has(oid, std::string("\x2B\6\1\2\1\1\3").c_str())) { uint32_t t = 98765432 + simNowUs() / 10000; std::string b; for (int i = 3; i >= 0; i--) b += (char)(t >> 8 * i); v = tlv(0x43, b); } else if (oid.find(std::string("\x19\3\2\1\5", 5)) != std::string::npos) v = tlv(2, "\2"); else v = tlv(4, "LaserJet SIM-400 (PRINTER-2F)");
  std::string vb = tlv(0x30, tlv(0x30, oid + v)), pdu = tlv(0xA2, std::string("\2\1\1\2\1\0\2\1\0", 9) + vb); answer(s, to, 161, tlv(0x30, std::string("\2\1\0\4\6public", 11) + pdu), 15);
}
static std::string nbName(std::string n, int suf) { n.resize(15, ' '); return n + (char)suf; }
static void nbstat(NetworkUDP& s, IPAddress to, S& d) {
  if (d.size() < 50 || (uint8_t)d[d.size() - 3] != 0x21) return; SimHost* h = simHostAt(to); if (!h || !(h->last == 10 || h->last == 20 || h->last == 30)) return; std::string dom = h->last == 20 ? "CORP" : "WORKGROUP";
  std::string r = d.substr(0, 2) + std::string("\x84\0\0\0\0\1\0\0\0\0", 10) + d.substr(12, 34) + std::string("\0\x21\0\1\0\0\0\0", 8), b; b += (char)3; b += nbName(h->name, 0) + std::string("\4\0", 2) + nbName(dom, 0) + std::string("\x84\0", 2) + nbName(h->name, 0x20) + std::string("\4\0", 2) + std::string((char*)h->mac, 6) + std::string(40, '\0'); r += (char)0; r += (char)b.size(); answer(s, to, 137, r + b, 14);
}
void simUdpOut(NetworkUDP& s, IPAddress to, uint16_t port, S& d) {
  if (simVictimUdp(s, to, port, d) || !simStaUp()) return;
  switch (port) { case 67: dhcpServer(s, d); break; case 5060: sip(s, to, d); break; case 1900: if (has(d, "M-SEARCH")) ssdp(s, d); break; case 161: snmp(s, to, d); break; case 137: nbstat(s, to, d); break;
    case 5353: if (has(d, "_googlecast")) { std::string l = "\x0B_googlecast\x04_tcp\x05local"; l += '\0'; std::string txt = "\x0Bmd=Sim Cast\x0B" "fn=TV-SALON", in = "\x08TV-SALON\xC0\x0C"; answer(s, lan(35), 5353, std::string("\0\0\x84\0\0\0\0\1\0\0\0\1", 12) + l + std::string("\0\x0C\0\1\0\0\0\x78\0\x0B", 10) + in + in + std::string("\0\x10\0\1\0\0\0\x78\0\x18", 10) + txt, 80); } break; }
}
