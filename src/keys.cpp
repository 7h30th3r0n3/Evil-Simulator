// Collects the key tests reported by the firmware copy (shim/sim_keys.h) and tells the page which keys do something now.
#include "rt.h"
#include "sim_keys.h"
#include <cstring>
#include <string>

static const uint64_t FRESH = 300000, BUSY = 1200000;   // µs: how long a test stays valid, and how long without a scan means "not listening"
struct Seen { uint64_t at = 0; uint32_t poll = 0; bool on = false; };
static Seen s_char[128], s_nav[8], s_txt, s_mod[2]; static uint32_t s_poll = 0; static uint64_t s_pollAt = 0; static bool s_textMode = false; static std::string s_last;
static void see(Seen& s) { s.at = simNowUs(); s.poll = s_poll; s.on = true; }
static bool live(const Seen& s) { return s.on && (simNowUs() - s.at < FRESH || s_poll - s.poll < 4); }
void simWant(unsigned char c) { if (c < 128) see(s_char[c]); } void simWantNav(uint8_t n) { if (n && n < 8) see(s_nav[n]); } void simWantText() { see(s_txt); } void simWantMod(char w) { see(s_mod[w == 'c']); }

// "13 96 116" = characters to light, plus "text", "any" (any key), "fn", "ctrl"
static void report() {
  std::string o; bool on[128] = {}; bool text = s_textMode || live(s_txt);
  if (simNowUs() - s_pollAt < BUSY) {
    for (int c = 1; c < 128; c++) if (live(s_char[c])) {   // what the board never delivers as a character would light a dead key
      if (c == '`' || (!s_textMode && (c == '\b' || strchr(";.,/", c)))) continue; if (c < ' ' && c != '\t' && c != '\b') continue; on[c >= 'A' && c <= 'Z' ? c + 32 : c] = true;
    }
    static const char kNav[] = {0, ';', '.', ',', '/', '\n', '`'};
    for (int n = 1; n < 7; n++) if (live(s_nav[n]) && !(s_textMode && n < 5)) { on[(int)kNav[n]] = true; if (n == 6 && !s_textMode) on[8] = true; }
    if (s_textMode) on[8] = true;
    for (int c = 1; c < 128; c++) if (on[c]) o += std::to_string(c) + " "; if (text) o += "text "; if (o.empty() && live(s_nav[7])) o = "any "; if (live(s_mod[0])) o += "fn "; if (live(s_mod[1])) o += "ctrl ";
  }
  if (o != s_last) { s_last = o; simEvent("keys", o.c_str()); }
}
void simKeyPoll(bool textMode) { s_poll++; s_pollAt = simNowUs(); s_textMode = textMode; static uint64_t next = 0; if (simNowUs() >= next) { next = simNowUs() + 60000; report(); } }
void simKeysClear() { for (auto& s : s_char) s.on = false; for (auto& s : s_nav) s.on = false; s_txt.on = s_mod[0].on = s_mod[1].on = false; }
void simKeysBegin() { simEvery(300, report); }
