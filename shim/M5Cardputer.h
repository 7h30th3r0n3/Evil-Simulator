#pragma once
#include "M5Unified.h"
#include <vector>
#define KEY_LEFT_CTRL 0x80
#define KEY_LEFT_SHIFT 0x81
#define KEY_LEFT_ALT 0x82
#define KEY_FN 0xff
#define KEY_OPT 0x00
#undef KEY_BACKSPACE
#undef KEY_TAB
#undef KEY_ENTER
#define KEY_BACKSPACE 0x2a
#define KEY_TAB 0x2b
#define KEY_ENTER 0x28
struct Point2D_t { int x, y; };
class Keyboard_Class {   // same semantics as M5Cardputer 1.1 updateKeysState(); matrix fed by the page
 public:
  struct KeysState { bool tab = false, fn = false, shift = false, ctrl = false, opt = false, alt = false, del = false, enter = false, space = false; uint8_t modifiers = 0; std::vector<char> word; std::vector<uint8_t> hid_keys, modifier_keys; };
  void begin() {} void updateKeyList() {} void updateKeysState(); KeysState& keysState() { return st_; } uint8_t isPressed(); bool isChange(); bool isKeyPressed(char c); bool capslocked() { return false; } void setCapsLocked(bool) {}
 private: KeysState st_; uint8_t last_ = 0;
};
namespace m5 { class M5_CARDPUTER { public: void begin(bool = true) { M5.begin(); } void begin(config_t, bool = true) { M5.begin(); } void update(); M5GFX& Display = M5.Display; M5GFX& Lcd = M5.Display; Power_Class& Power = M5.Power; Speaker_Class& Speaker = M5.Speaker; Mic_Class& Mic = M5.Mic; Button_Class& BtnA = M5.BtnA; Keyboard_Class Keyboard; }; }
extern m5::M5_CARDPUTER M5Cardputer;
