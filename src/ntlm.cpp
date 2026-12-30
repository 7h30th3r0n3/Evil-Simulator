#include "ntlm.h"
#include <esp_random.h>
#include <mbedtls/md.h>
#include <mbedtls/base64.h>
#include <string.h>
#include <time.h>
#include <vector>
std::string le(uint64_t v, int n) { std::string s; while (n--) { s += (char)v; v >>= 8; } return s; }
uint64_t rdLe(const std::string& s, size_t p, int n) { uint64_t v = 0; if (p + n > s.size()) return 0; while (n--) v = v << 8 | (uint8_t)s[p + n]; return v; }
std::string utf16(const std::string& s) { std::string o; for (char c : s) { o += c; o += '\0'; } return o; }
static std::string narrow(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i += 2) o += s[i]; return o; }
std::string b64(const std::string& d) { std::vector<uint8_t> o(d.size() * 4 / 3 + 8); size_t n = 0; mbedtls_base64_encode(o.data(), o.size(), &n, (const uint8_t*)d.data(), d.size()); return std::string((char*)o.data(), n); }
std::string unb64(const std::string& s) { std::vector<uint8_t> o(s.size() + 4); size_t n = 0; if (mbedtls_base64_decode(o.data(), o.size(), &n, (const uint8_t*)s.data(), s.size())) return ""; return std::string((char*)o.data(), n); }
std::string hmacMd5(const std::string& k, const std::string& d) { uint8_t o[16]; mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_MD5), (const uint8_t*)k.data(), k.size(), (const uint8_t*)d.data(), d.size(), o); return std::string((char*)o, 16); }
std::string md4(const std::string& in) {
  std::string m = in; m += (char)0x80; while (m.size() % 64 != 56) m += '\0'; m += le((uint64_t)in.size() * 8, 8);
  uint32_t a = 0x67452301, b = 0xefcdab89, c = 0x98badcfe, d = 0x10325476; auto rol = [](uint32_t x, int n) { return x << n | x >> (32 - n); };
  for (size_t o = 0; o < m.size(); o += 64) {
    uint32_t x[16], A = a, B = b, C = c, D = d; for (int i = 0; i < 16; i++) x[i] = rdLe(m, o + i * 4, 4);
    static const int s1[] = {3, 7, 11, 19}, s2[] = {3, 5, 9, 13}, s3[] = {3, 9, 11, 15}, k3[] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15};
    for (int i = 0; i < 48; i++) {
      uint32_t f; int s; if (i < 16) { f = (b & c | ~b & d) + x[i]; s = s1[i & 3]; } else if (i < 32) { int j = i - 16; f = (b & c | b & d | c & d) + x[(j & 3) * 4 + j / 4] + 0x5a827999; s = s2[i & 3]; } else { f = (b ^ c ^ d) + x[k3[i - 32]] + 0x6ed9eba1; s = s3[i & 3]; }
      uint32_t t = rol(a + f, s); a = d; d = c; c = b; b = t;
    }
    a += A; b += B; c += C; d += D;
  }
  return le(a, 4) + le(b, 4) + le(c, 4) + le(d, 4);
}
static const std::string SIG("NTLMSSP\0", 8);
static std::string rnd(int n) { std::string s(n, 0); esp_fill_random(&s[0], n); return s; }
static std::string up(std::string s) { for (auto& c : s) c = toupper(c); return s; }
static std::string filetime() { return le(((uint64_t)time(nullptr) + 11644473600ull) * 10000000ull, 8); }
std::string ntlmType1() { return SIG + le(1, 4) + le(0xE2088297, 4) + std::string(16, '\0') + le(0x0F0000000A005A2Bull, 8); }
std::string ntlmType2(const std::string& ch, const std::string& host, const std::string& dom) {
  auto av = [](int id, const std::string& v) { return le(id, 2) + le(v.size(), 2) + v; };
  std::string dns = host; for (auto& c : dns) c = tolower(c); std::string ti = av(2, utf16(dom)) + av(1, utf16(host)) + av(4, utf16(dom == "CORP" ? "corp.example" : dom)) + av(3, utf16(dom == "CORP" ? dns + ".corp.example" : host)) + av(7, filetime()) + le(0, 4), tn = utf16(dom);
  return SIG + le(2, 4) + le(tn.size(), 2) + le(tn.size(), 2) + le(56, 4) + le(0xE2898215, 4) + ch + std::string(8, '\0') + le(ti.size(), 2) + le(ti.size(), 2) + le(56 + tn.size(), 4) + le(0x0F0000000A005A2Bull, 8) + tn + ti;
}
std::string ntlmType3(const std::string& t2, const std::string& user, const std::string& dom, const std::string& host, const std::string& pass) {
  std::string ch = t2.size() >= 32 ? t2.substr(24, 8) : rnd(8), ti; if (t2.size() >= 48) { size_t n = rdLe(t2, 40, 2), o = rdLe(t2, 44, 4); if (o + n <= t2.size()) ti = t2.substr(o, n); }
  std::string key = hmacMd5(md4(utf16(pass)), utf16(up(user) + dom)), cc = rnd(8), blob = le(0x0101, 8) + filetime() + cc + le(0, 4) + ti + le(0, 4), nt = hmacMd5(key, ch + blob) + blob, lm = hmacMd5(key, ch + cc) + cc;
  std::string D = utf16(dom), U = utf16(user), W = utf16(host), h = SIG + le(3, 4), body; size_t off = 64;
  auto f = [&](const std::string& v) { h += le(v.size(), 2) + le(v.size(), 2) + le(off, 4); off += v.size(); body += v; };
  f(lm); f(nt); f(D); f(U); f(W); f(""); return h + le(0xE2888215, 4) + body;
}
bool ntlmParse3(const std::string& t, NtlmLogin& l, std::string& nt) {
  if (t.size() < 52 || t.compare(0, 8, SIG)) return false; auto f = [&](int p) { size_t n = rdLe(t, p, 2), o = rdLe(t, p + 4, 4); return o + n <= t.size() ? t.substr(o, n) : std::string(); };
  nt = f(20); l.domain = narrow(f(28)); l.user = narrow(f(36)); l.anonymous = l.user.empty(); return true;
}
bool ntlmCheck(const std::string& t3, const std::string& ch, const std::string& pass) {
  NtlmLogin l; std::string nt; if (!ntlmParse3(t3, l, nt) || nt.size() < 24) return false; return hmacMd5(hmacMd5(md4(utf16(pass)), utf16(up(l.user) + l.domain)), ch + nt.substr(16)) == nt.substr(0, 16);
}
