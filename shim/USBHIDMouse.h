#pragma once
#include "Arduino.h"
#define MOUSE_LEFT 1
#define MOUSE_RIGHT 2
#define MOUSE_MIDDLE 4
void simHidMouse(int x, int y, int w);
class USBHIDMouse { public: void begin() {} void end() {} void click(uint8_t = 1) {} void move(int8_t x, int8_t y, int8_t w = 0, int8_t = 0) { simHidMouse(x, y, w); } void press(uint8_t = 1) {} void release(uint8_t = 1) {} bool isPressed(uint8_t = 1) { return false; } };
