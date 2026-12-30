#pragma once
// Which keys does the firmware listen to right now? tools/key-hints.py makes the browser copy of the sources use these
// types, so each comparison with a key or a direction is noted. The page then lights those keys up.
#include <stdint.h>
void simWant(unsigned char c);          // a character the current screen tests for
void simWantNav(uint8_t nav);           // evil::Nav value
void simWantText();                     // any printable character
void simWantMod(char which);            // 'f' Fn, 'c' Ctrl
void simKeyPoll(bool textMode);         // the keyboard was scanned
struct SimKey {
  char c; constexpr SimKey(int v = 0) : c((char)v) {} constexpr operator char() const { return c; }
  bool operator==(char b) const { simWant(b); return c == b; } bool operator==(int b) const { if (b) simWant(b); return c == b; }
  bool operator!=(char b) const { if (b) simWant(b); return c != b; } bool operator!=(int b) const { if (b) simWant(b); return c != b; }
  bool operator>=(char b) const { note(b); return c >= b; } bool operator>=(int b) const { note(b); return c >= b; }
  SimKey operator|(int b) const { return SimKey(c ? c | b : 0); }
  SimKey& operator-=(int b) { c -= b; return *this; } SimKey& operator+=(int b) { c += b; return *this; } SimKey& operator|=(int b) { c |= b; return *this; }
 private: static void note(int b) { if (b == ' ' || b == ' ' + 1) simWantText(); }
};
struct SimMod { bool v; char w; SimMod(bool b = false, char k = 'f') : v(b), w(k) {} SimMod& operator=(bool b) { v = b; return *this; } operator bool() const { simWantMod(w); return v; } };
inline SimKey tolower(SimKey k) { return SimKey(k.c >= 'A' && k.c <= 'Z' ? k.c + 32 : k.c); }
inline SimKey toupper(SimKey k) { return SimKey(k.c >= 'a' && k.c <= 'z' ? k.c - 32 : k.c); }
// x >= a && x <= b
inline bool simRange(const SimKey& k, char a, char b) { if (a == ' ' || b - a > 24) simWantText(); else for (int i = a; i <= b; i++) simWant(i); return k.c >= a && k.c <= b; }
template <class T> inline bool simRange(const T& k, char a, char b) { return k >= a && k <= b; }
template <class... C> inline void simWantAll(C... c) { (simWant((unsigned char)c), ...); }
