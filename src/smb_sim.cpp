// A small SMB2 file server for the fictional hosts: NTLM logon, shares, folders, files, srvsvc and samr.
#include "net.h"
#include "ntlm.h"
#include "rt.h"
#include <map>
struct SmbHost { const char *name, *domain; bool anon; std::map<std::string, std::string> users; std::vector<std::string> shares; std::vector<std::string> closed; std::map<std::string, std::string> files; };
static std::string blob(size_t n) { std::string s(n, 0); for (size_t i = 0; i < n; i++) s[i] = (char)(i * 31 + i / 7); return s; }
static std::map<int, SmbHost>& hosts() {
  static std::map<int, SmbHost> h;
  if (h.empty()) {
    h[10] = {"NAS-LAB", "WORKGROUP", true, {{"ADMIN", "admin123"}, {"GUEST", ""}, {"BACKUP", "backup"}}, {"public", "media", "backup", "homes", "IPC$"}, {"homes"}, {
      {"public\\welcome.txt", "Welcome on NAS-LAB.\r\nPut shared files here. Everything on this server is invented.\r\n"}, {"public\\menu-canteen.pdf", "%PDF-1.4\n% simulated document\n"}, {"public\\photos\\team-2024.jpg", blob(48200)}, {"public\\photos\\office.jpg", blob(31150)},
      {"media\\music\\intro.mp3", blob(90000)}, {"media\\films\\readme.txt", "Nothing to watch yet.\r\n"},
      {"backup\\router\\config.bak", "hostname gateway\nadmin_password=example-only\n"}, {"backup\\web\\.env", "DB_HOST=10.0.0.5\nDB_USER=shop\nDB_PASSWORD=example-only\n"}, {"backup\\web\\site.sql", "-- simulated dump\nCREATE TABLE users(id INT);\n"}, {"backup\\keys\\id_rsa", "(simulated key: there is nothing here)\n"}, {"backup\\passwords-old.txt", "vpn: example-only\nwifi: password123\n"},
      {"homes\\admin\\notes.txt", "Change the NAS password (still admin123).\r\n"}, {"homes\\admin\\vault.kdbx", blob(2300)}}};
    h[20] = {"DC01", "CORP", true, {{"ADMINISTRATOR", "P@ssw0rd"}, {"J.MARTIN", "Password1"}, {"SVC-BACKUP", "backup"}}, {"ADMIN$", "C$", "IPC$", "NETLOGON", "SYSVOL", "Accounting"}, {"ADMIN$", "C$", "Accounting"}, {
      {"NETLOGON\\logon.bat", "@echo off\r\nnet use S: \\\\nas-lab\\public\r\n"}, {"SYSVOL\\corp.example\\Policies\\readme.txt", "Group policies (simulated).\r\n"}, {"SYSVOL\\corp.example\\scripts\\map-drives.ps1", "New-PSDrive -Name S -Root \\\\nas-lab\\public\r\n"},
      {"Accounting\\budget-2025.xlsx", blob(18400)}, {"Accounting\\bank-credentials.txt", "example-only\r\n"}, {"C$\\Users\\Administrator\\Desktop\\todo.txt", "Disable anonymous enumeration.\r\n"}, {"ADMIN$\\win.ini", "[fonts]\r\n"}}};
    h[30] = {"DESKTOP-WIN11", "WORKGROUP", false, {{"USER", "123456"}}, {"ADMIN$", "C$", "IPC$", "Users"}, {}, {{"Users\\Public\\Documents\\holiday.txt", "Two weeks in August.\r\n"}, {"C$\\Windows\\win.ini", "[fonts]\r\n"}, {"ADMIN$\\win.ini", "[fonts]\r\n"}}};
  }
  return h;
}
bool simHasSmb(int last) { return hosts().count(last); }
static std::string low(std::string s) { for (auto& c : s) c = tolower(c); return s; }
struct SmbSess { SmbHost* h; std::string ch; std::string user; bool anon = false, authed = false; uint32_t nextTree = 1; std::map<uint32_t, std::string> trees; struct Fid { std::string share, path, pipe; bool dir, listed; }; std::map<uint64_t, Fid> fids; uint64_t nextFid = 1; };

// ---- RPC pipes ----
static std::string pad4(std::string s) { while (s.size() % 4) s += '\0'; return s; }
static std::string ndrStr(const std::string& s, bool nul) { std::string w = utf16(s); if (nul) w += std::string(2, '\0'); uint32_t n = w.size() / 2; return pad4(le(n, 4) + le(0, 4) + le(n, 4) + w); }
static std::string rpcResp(uint32_t call, const std::string& stub) { return std::string("\5\0\2\3", 4) + le(0x10, 4) + le(24 + stub.size(), 2) + le(0, 2) + le(call, 4) + le(stub.size(), 4) + le(0, 4) + stub; }
static std::string enumBuf(const std::vector<std::pair<uint32_t, std::string>>& v) { std::string o = le(0, 4) + le(0x20000, 4) + le(v.size(), 4) + le(0x20004, 4) + le(v.size(), 4), n; int k = 0; for (auto& x : v) { o += le(x.first, 4) + le(x.second.size() * 2, 2) + le(x.second.size() * 2, 2) + le(0x20008 + 4 * k++, 4); n += ndrStr(x.second, false); } return o + n + le(v.size(), 4) + le(0, 4); }
static std::string rpc(SmbSess& s, const std::string& pipe, const std::string& q) {
  if (q.size() < 16) return ""; uint32_t call = rdLe(q, 12, 4); if (q[2] == 11) return std::string("\5\0\14\3", 4) + le(0x10, 4) + le(60, 2) + le(0, 2) + le(call, 4) + le(4280, 2) + le(4280, 2) + le(0x1234, 4) + std::string(32, '\0');
  int op = rdLe(q, 22, 2); std::string H = std::string(4, '\0') + "simulatedhandle!"; H.resize(20, 'x');
  if (pipe == "srvsvc") {
    auto& sh = s.h->shares; std::string o = le(1, 4) + le(1, 4) + le(0x20000, 4) + le(sh.size(), 4) + le(0x20004, 4) + le(sh.size(), 4), n; int k = 0;
    for (auto& x : sh) { o += le(0x20008 + 8 * k, 4) + le(x == "IPC$" ? 0x80000003u : x.back() == '$' ? 0x80000000u : 0, 4) + le(0x2000C + 8 * k, 4); k++; n += ndrStr(x, true) + ndrStr("", true); } return rpcResp(call, o + n + le(sh.size(), 4) + le(0, 8));
  }
  switch (op) {
    case 0: case 7: return rpcResp(call, H + le(0, 4));
    case 6: return rpcResp(call, enumBuf({{0, s.h->domain}, {0, "Builtin"}}));
    case 5: { std::string o = le(0x20000, 4) + le(4, 4) + std::string("\1\4\0\0\0\0\0\5", 8) + le(21, 4) + le(1004336348, 4) + le(1177238915, 4) + le(682003330, 4); return rpcResp(call, o + le(0, 4)); }
    case 8: { int64_t day = 864000000000ll, min = 600000000ll; if (rdLe(q, 44, 2) == 12) return rpcResp(call, le(0x20000, 4) + le(12, 4) + le(-30 * min, 8) + le(-30 * min, 8) + le(5, 4) + le(0, 4)); return rpcResp(call, le(0x20000, 4) + le(1, 4) + le(7, 2) + le(24, 2) + le(1, 4) + le(-42 * day, 8) + le(-day, 8) + le(0, 4)); }
    case 13: if (!strcmp(s.h->name, "DC01")) return rpcResp(call, enumBuf({{500, "Administrator"}, {501, "Guest"}, {502, "krbtgt"}, {1103, "j.martin"}, {1104, "s.durand"}, {1105, "a.lopez"}, {1106, "helpdesk"}, {1107, "svc-backup"}, {1108, "svc-print"}, {1000, "DC01$"}})); return rpcResp(call, enumBuf({{500, "admin"}, {501, "guest"}, {1000, "backup"}}));
  }
  return rpcResp(call, std::string(24, '\0'));
}

static std::string reply(SmbSess& s, const std::string& p) {
  int cmd = rdLe(p, 12, 2); uint32_t tree = rdLe(p, 36, 4), st = 0; std::string b; const std::string q = p.substr(64); std::string share = s.trees.count(tree) ? s.trees[tree] : "";
  auto narrowAt = [&](size_t off, size_t n) { std::string o; for (size_t i = 0; i + 1 < n && off + i < p.size(); i += 2) o += p[off + i]; return o; };
  switch (cmd) {
    case 0: b = le(65, 2) + le(1, 2) + le(0x0210, 2) + le(0, 2) + std::string("simulated-server").substr(0, 16) + le(7, 4) + le(65536, 4) + le(65536, 4) + le(65536, 4) + le(0, 8) + le(0, 8) + le(128, 2) + le(0, 2) + le(0, 4); break;
    case 1: {
      size_t n = p.find(std::string("NTLMSSP\0", 8)); if (n == std::string::npos) { st = 0xC000000D; b = le(9, 2) + le(0, 6); break; } std::string t = p.substr(n);
      if (t[8] == 1) { s.ch = le((uint64_t)esp_random() << 32 | esp_random(), 8); std::string t2 = ntlmType2(s.ch, s.h->name, s.h->domain); st = 0xC0000016; b = le(9, 2) + le(0, 2) + le(72, 2) + le(t2.size(), 2) + t2; break; }
      NtlmLogin l; std::string nt; ntlmParse3(t, l, nt); std::string U = l.user; for (auto& c : U) c = toupper(c); auto it = s.h->users.find(U);
      if (l.anonymous) { if (!s.h->anon) st = 0xC0000022; else s.anon = true; } else if (it == s.h->users.end() || !ntlmCheck(t, s.ch, it->second)) st = 0xC000006D; else { s.user = l.user; s.anon = U == "GUEST"; simEvent("lan", (std::string(s.h->name) + ": " + l.user + " logged on over SMB").c_str()); }
      s.authed = !st; b = le(9, 2) + le(s.anon ? 2 : 0, 2) + le(72, 2) + le(0, 2); break; }
    case 3: { std::string path = narrowAt(rdLe(q, 4, 2), rdLe(q, 6, 2)), sh = path.substr(path.rfind('\\') + 1), hit; for (auto& x : s.h->shares) if (low(x) == low(sh)) hit = x;
      bool closed = false; for (auto& x : s.h->closed) closed |= x == hit; if (hit.empty()) st = 0xC00000CC; else if (closed && s.anon) st = 0xC0000022; else { tree = s.nextTree++; s.trees[tree] = hit; } b = le(16, 2) + le(hit == "IPC$" ? 2 : 1, 2) + le(0, 4) + le(0x001F01FF, 4) + le(0, 4); break; }
    case 4: s.trees.erase(tree); b = le(4, 4); break;
    case 5: {
      std::string name = narrowAt(rdLe(q, 44, 2), rdLe(q, 46, 2)); uint32_t dispo = rdLe(q, 36, 4), opt = rdLe(q, 40, 4); SmbSess::Fid f; f.share = share; f.path = name; f.dir = false; f.listed = false; uint64_t size = 0; std::string full = low(share + (name.empty() ? "" : "\\" + name)); bool found = false;
      if (share == "IPC$") { found = true; f.pipe = low(name); } else for (auto& x : s.h->files) { std::string k = low(x.first); if (k == full) { found = true; size = x.second.size(); f.path = x.first; } else if (k.compare(0, full.size() + 1, full + "\\") == 0) { found = f.dir = true; f.path = x.first.substr(0, full.size()); } } if (!found && name.empty()) found = f.dir = true, f.path = share;
      if (!found && dispo >= 2) { if (s.anon && share != "public") st = 0xC0000022; else { f.path = share + "\\" + name; if (!(opt & 0x1000)) s.h->files[f.path] = ""; found = true; } }
      if (!found && !st) st = 0xC0000034; if (st) { b = le(9, 2) + le(0, 7); break; } uint64_t id = s.nextFid++; s.fids[id] = f;
      b = le(89, 2) + le(0, 2) + le(1, 4) + std::string(32, '\0') + le(size, 8) + le(size, 8) + le(f.dir ? 0x10 : 0x20, 4) + le(0, 4) + le(id, 8) + le(id, 8) + le(0, 8); break; }
    case 6: s.fids.erase(rdLe(q, 8, 8)); b = le(60, 2) + std::string(58, '\0'); break;
    case 8: { auto it = s.fids.find(rdLe(q, 16, 8)); std::string d; if (it != s.fids.end()) { size_t o = rdLe(q, 8, 8), n = rdLe(q, 4, 4); if (!it->second.pipe.empty()) { d = it->second.path; } else { auto& c = s.h->files[it->second.path]; if (o < c.size()) d = c.substr(o, n); } } b = le(17, 2) + le(80, 2) + le(d.size(), 4) + le(0, 8) + d; break; }
    case 9: { auto it = s.fids.find(rdLe(q, 16, 8)); size_t off = rdLe(q, 2, 2), n = rdLe(q, 4, 4), at = rdLe(q, 8, 8); std::string d = off < p.size() ? p.substr(off, n) : ""; if (it != s.fids.end()) { if (!it->second.pipe.empty()) it->second.path = rpc(s, it->second.pipe, d); else { auto& c = s.h->files[it->second.path]; if (c.size() < at + d.size()) c.resize(at + d.size()); c.replace(at, d.size(), d); } } b = le(17, 2) + le(0, 2) + le(d.size(), 4) + le(0, 8); break; }
    case 14: {
      auto it = s.fids.find(rdLe(q, 8, 8)); if (it == s.fids.end() || (it->second.listed && !(q[3] & 1))) { st = 0x80000006; b = le(9, 2) + le(0, 7); break; } it->second.listed = true; std::map<std::string, std::pair<bool, uint64_t>> ls; ls["."] = ls[".."] = {true, 0}; std::string pre = it->second.path + "\\";
      for (auto& x : s.h->files) if (x.first.compare(0, pre.size(), pre) == 0) { std::string r = x.first.substr(pre.size()); size_t k = r.find('\\'); if (k == std::string::npos) ls[r] = {false, x.second.size()}; else ls[r.substr(0, k)] = {true, 0}; }
      std::string d; size_t left = ls.size(); for (auto& x : ls) { std::string n = utf16(x.first), e = std::string(36, '\0') + le(x.second.second, 8) + le(x.second.second, 8) + le(x.second.first ? 0x10 : 0x20, 4) + le(n.size(), 4) + n; while ((e.size() + 4) % 8) e += '\0'; d += le(--left ? e.size() + 4 : 0, 4) + e; } b = le(9, 2) + le(72, 2) + le(d.size(), 4) + d; break; }
    default: st = 0xC00000BB; b = le(9, 2) + le(0, 7);
  }
  return std::string("\xFESMB", 4) + le(64, 2) + le(1, 2) + le(st, 4) + le(cmd, 2) + le(1, 2) + le(1, 4) + le(0, 4) + p.substr(24, 8) + le(0, 4) + le(tree, 4) + le(cmd ? 0x5100000001ull : 0, 8) + std::string(16, '\0') + b;
}
void simSmbServe(SimConn& c, int last) {
  auto s = std::make_shared<SmbSess>(); s->h = &hosts()[last];
  c.onData = [s](SimConn& c) { while (c.in.size() >= 4) { size_t n = (uint8_t)c.in[1] << 16 | (uint8_t)c.in[2] << 8 | (uint8_t)c.in[3]; if (c.in.size() < 4 + n) return; std::string p = c.in.substr(4, n); c.in.erase(0, 4 + n); if (n < 64 || (uint8_t)p[0] != 0xFE) { c.fin(); return; } std::string r = reply(*s, p); std::string h; h += '\0'; h += (char)(r.size() >> 16); h += (char)(r.size() >> 8); h += (char)r.size(); c.send(h + r, 6); } };
}
