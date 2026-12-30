#pragma once
// Evil-Simulator: Arduino-ESP32 surface used by the firmware, backed by src/rt.cpp.
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include <ctype.h>
#include <algorithm>
#include <functional>
#include <time.h>
#include <sys/time.h>

#ifndef ESP_PLATFORM_SIM
#define ESP_PLATFORM_SIM 1
#endif
typedef bool    boolean;
typedef uint8_t byte;
typedef unsigned int word;

#define HIGH 0x1
#define LOW  0x0
#define INPUT 0x01
#define OUTPUT 0x03
#define PULLUP 0x04
#define INPUT_PULLUP 0x05
#define PULLDOWN 0x08
#define INPUT_PULLDOWN 0x09
#define OPEN_DRAIN 0x10
#define OUTPUT_OPEN_DRAIN 0x13
#define ANALOG 0xC0
#define RISING 0x01
#define FALLING 0x02
#define CHANGE 0x03
#define ONLOW 0x04
#define ONHIGH 0x05
#define LSBFIRST 0
#define MSBFIRST 1
#define PI 3.1415926535897932384626433832795
#define HALF_PI 1.5707963267948966192313216916398
#define TWO_PI 6.283185307179586476925286766559
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)
#define sq(x) ((x) * (x))
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define lowByte(w) ((uint8_t)((w) & 0xff))
#define highByte(w) ((uint8_t)((w) >> 8))
#define bitRead(value, bit) (((value) >> (bit)) & 0x01)
#define bitSet(value, bit) ((value) |= (1UL << (bit)))
#define bitClear(value, bit) ((value) &= ~(1UL << (bit)))
#define bitWrite(value, bit, bitvalue) ((bitvalue) ? bitSet(value, bit) : bitClear(value, bit))
#define bit(b) (1UL << (b))
#define _BV(b) (1UL << (b))

#define IRAM_ATTR
#define DRAM_ATTR
#define EXT_RAM_ATTR
#define EXT_RAM_BSS_ATTR
#define RTC_DATA_ATTR
#define RTC_NOINIT_ATTR
#define ARDUINO_ISR_ATTR
#define F_CPU 240000000L

using std::min;
using std::max;
using std::isinf;
using std::isnan;
using ::round;

#include "pgmspace.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_mac.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#ifdef __cplusplus
extern "C" {
#endif
unsigned long millis(void);
unsigned long micros(void);
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
void yield(void);
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t val);
int  digitalRead(uint8_t pin);
uint16_t analogRead(uint8_t pin);
uint32_t analogReadMilliVolts(uint8_t pin);
void attachInterrupt(uint8_t pin, void (*h)(void), int mode);
void attachInterruptArg(uint8_t pin, void (*h)(void*), void* arg, int mode);
void detachInterrupt(uint8_t pin);
bool ledcAttach(uint8_t pin, uint32_t freq, uint8_t res);
bool ledcWrite(uint8_t pin, uint32_t duty);
bool ledcDetach(uint8_t pin);
uint32_t ledcWriteTone(uint8_t pin, uint32_t freq);
void neopixelWrite(uint8_t pin, uint8_t r, uint8_t g, uint8_t b);
bool setCpuFrequencyMhz(uint32_t mhz);
uint32_t getCpuFrequencyMhz(void);
uint32_t getXtalFrequencyMhz(void);
uint32_t getApbFrequency(void);
void configTime(long gmtOffset_sec, int daylightOffset_sec, const char* s1, const char* s2 = nullptr, const char* s3 = nullptr);
void configTzTime(const char* tz, const char* s1, const char* s2 = nullptr, const char* s3 = nullptr);
bool getLocalTime(struct tm* info, uint32_t ms = 5000);
float temperatureRead(void);
size_t strlcpy(char* dst, const char* src, size_t n);
size_t strlcat(char* dst, const char* src, size_t n);
#ifdef __cplusplus
}
unsigned long pulseIn(uint8_t pin, uint8_t state, unsigned long timeout = 1000000L);
void disableCore0WDT(); void enableCore0WDT(); void disableCore1WDT(); void enableCore1WDT();
void disableLoopWDT(); void enableLoopWDT();
#define rgbLedWrite neopixelWrite
#define digitalPinToInterrupt(p) (p)
#define interrupts()
#define noInterrupts()
#define xPortGetCoreID() 1
static inline bool psramFound() { return false; }
static inline void* ps_malloc(size_t n) { return malloc(n); }
static inline void* ps_calloc(size_t n, size_t s) { return calloc(n, s); }
static inline void* ps_realloc(void* p, size_t n) { return realloc(p, n); }

long random(long howbig);
long random(long howsmall, long howbig);
void randomSeed(unsigned long seed);
long map(long x, long in_min, long in_max, long out_min, long out_max);
uint16_t makeWord(uint16_t w);
uint16_t makeWord(byte h, byte l);

#include "stdlib_noniso.h"
#include "WCharacter.h"
#include "WString.h"
#include "Printable.h"
#include "Print.h"
#include "Stream.h"
#include "IPAddress.h"
#include "MacAddress.h"
#include "Client.h"
#include "Server.h"
#include "Udp.h"
#include "HardwareSerial.h"
#include "Esp.h"
#endif
