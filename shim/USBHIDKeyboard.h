#pragma once
// USB keyboard: keystrokes are typed into the page's "victim PC" panel.
#include "Arduino.h"
#undef KEY_BACKSPACE
#undef KEY_TAB
#define KEY_BACKSPACE 0xB2
#define KEY_TAB 0xB3
#define LED_NUMLOCK 1
#define LED_CAPSLOCK 2
#define LED_SCROLLLOCK 4
#define KEY_LEFT_CTRL 0x80
#define KEY_LEFT_SHIFT 0x81
#define KEY_LEFT_ALT 0x82
#define KEY_LEFT_GUI 0x83
#define KEY_RIGHT_CTRL 0x84
#define KEY_RIGHT_SHIFT 0x85
#define KEY_RIGHT_ALT 0x86
#define KEY_RIGHT_GUI 0x87
#define KEY_UP_ARROW 0xDA
#define KEY_DOWN_ARROW 0xD9
#define KEY_LEFT_ARROW 0xD8
#define KEY_RIGHT_ARROW 0xD7
#define KEY_MENU 0xED
#define KEY_SPACE 0x20
#define KEY_RETURN 0xB0
#define KEY_ESC 0xB1
#define KEY_INSERT 0xD1
#define KEY_DELETE 0xD4
#define KEY_PAGE_UP 0xD3
#define KEY_PAGE_DOWN 0xD6
#define KEY_HOME 0xD2
#define KEY_END 0xD5
#define KEY_NUM_LOCK 0xDB
#define KEY_CAPS_LOCK 0xC1
#define KEY_F1 0xC2
#define KEY_F2 0xC3
#define KEY_F3 0xC4
#define KEY_F4 0xC5
#define KEY_F5 0xC6
#define KEY_F6 0xC7
#define KEY_F7 0xC8
#define KEY_F8 0xC9
#define KEY_F9 0xCA
#define KEY_F10 0xCB
#define KEY_F11 0xCC
#define KEY_F12 0xCD
#define KEY_PRINT_SCREEN 0xCE
#define KEY_SCROLL_LOCK 0xCF
#define KEY_PAUSE 0xD0
extern const uint8_t KeyboardLayout_de_DE[], KeyboardLayout_en_US[], KeyboardLayout_es_ES[], KeyboardLayout_fr_CH[], KeyboardLayout_fr_FR[], KeyboardLayout_it_IT[], KeyboardLayout_pt_PT[], KeyboardLayout_pt_BR[], KeyboardLayout_sv_SE[], KeyboardLayout_da_DK[], KeyboardLayout_hu_HU[];
typedef struct { uint8_t modifiers, reserved, keys[6]; } KeyReport;
void simHidKey(int k, int down);
class USBHIDKeyboard : public Print { public: void begin(const uint8_t* = nullptr) {} void end() {} size_t write(uint8_t k) override { simHidKey(k, 2); return 1; } size_t write(const uint8_t* b, size_t n) override { for (size_t i = 0; i < n; i++) write(b[i]); return n; } size_t press(uint8_t k) { simHidKey(k, 1); return 1; } size_t release(uint8_t k) { simHidKey(k, 0); return 1; } void releaseAll() { simHidKey(-1, 0); } size_t pressRaw(uint8_t) { return 1; } size_t releaseRaw(uint8_t) { return 1; } void sendReport(KeyReport*) {} void setShiftKeyReports(bool) {} };
