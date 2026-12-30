#pragma once
// M5Unified stand-in around the *real* M5GFX drawing code (vendor/M5GFX).
#include "Arduino.h"
#include "FS.h"
#include "SD.h"
#include <M5GFX.h>
namespace m5 {
using board_t = m5gfx::board_t;
class Speaker_Class { public: bool begin() { return true; } void end() {} bool isEnabled() { return true; } bool isRunning() { return true; } bool isPlaying(uint8_t = 0); size_t getPlayingChannels() { return isPlaying() ? 1 : 0; } void setVolume(uint8_t v); uint8_t getVolume() { return vol_; } void setAllChannelVolume(uint8_t) {} void setChannelVolume(uint8_t, uint8_t) {}
  bool tone(float hz, uint32_t ms = 0xFFFFFFFF, int ch = -1, bool stop = true); void stop(); void stop(uint8_t) { stop(); }
  bool playRaw(const int16_t* d, size_t n, uint32_t rate = 44100, bool stereo = false, uint32_t rep = 1, int ch = -1, bool stop = false); bool playRaw(const uint8_t*, size_t, uint32_t = 44100, bool = false, uint32_t = 1, int = -1, bool = false) { return true; }
 private: uint8_t vol_ = 180; double until_ = 0; };
class Mic_Class { public: bool begin() { return false; } void end() {} bool isEnabled() { return false; } bool record(int16_t*, size_t, uint32_t = 16000) { return false; } bool isRecording() { return false; } };
class Power_Class { public: int32_t getBatteryLevel() { return 87; } int16_t getBatteryVoltage() { return 4050; } bool isCharging() { return false; } void powerOff() {} void setExtOutput(bool) {} void setLed(uint8_t) {} void setVibration(uint8_t) {} };
class IMU_Class { public: bool isEnabled() { return true; } int update(); bool getAccel(float* x, float* y, float* z); bool getGyro(float* x, float* y, float* z); bool getMag(float* x, float* y, float* z); };
class Button_Class { public: bool isPressed() const { return false; } bool wasPressed() const { return false; } bool wasClicked() const { return false; } bool wasReleased() const { return false; } bool isHolding() const { return false; } bool pressedFor(uint32_t) const { return false; } bool wasHold() const { return false; } };
struct touch_detail_t { int x = 0, y = 0; bool isPressed() const { return false; } bool wasPressed() const { return false; } bool wasClicked() const { return false; } };
class Touch_Class { public: bool isEnabled() { return false; } int getCount() { return 0; } touch_detail_t getDetail(int = 0) { return {}; } };
class I2C_Class { public: bool begin() { return true; } bool isEnabled() { return true; } };
struct config_t { bool internal_imu = true, internal_spk = true, internal_mic = true, clear_display = true, output_power = true; uint32_t serial_baudrate = 115200; int fallback_board = 0; };
class M5Unified { public: using config_t = m5::config_t; config_t config() { return {}; } void begin(); void begin(config_t) { begin(); } void update() {} board_t getBoard() { return board_t::board_M5CardputerADV; } void delay(uint32_t ms) { ::delay(ms); } Button_Class& getButton(size_t) { return BtnA; }
  M5GFX Display; M5GFX& Lcd = Display; Speaker_Class Speaker; Mic_Class Mic; Power_Class Power; IMU_Class Imu; Button_Class BtnA, BtnB, BtnC, BtnPWR; Touch_Class Touch; };
}
extern m5::M5Unified M5;
