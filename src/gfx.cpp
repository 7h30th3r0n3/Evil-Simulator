// M5GFX (real drawing code) on a 240x135 RGB565 framebuffer that the page reads, plus the
// M5Unified / M5Cardputer objects: keyboard matrix, speaker and IMU.
#include "rt.h"
#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <M5Cardputer.h>
#include <lgfx/v1/panel/Panel_FrameBufferBase.hpp>
#include <emscripten.h>
#define LGFX_V1_IMPLEMENTATION
#include <lgfx/v1/panel/Panel_FrameBufferBase.inl>
#undef LGFX_V1_IMPLEMENTATION

static constexpr int W = 240, H = 135;
static uint16_t s_fb[W * H]; static uint8_t s_bright = 255; static bool s_sleep = false;

struct Panel_Page : public lgfx::Panel_FrameBufferBase {
  uint8_t* lines[H];
  Panel_Page() {
    for (int y = 0; y < H; y++) lines[y] = (uint8_t*)&s_fb[y * W];
    _lines_buffer = lines; auto c = config(); c.memory_width = c.panel_width = W; c.memory_height = c.panel_height = H; config(c);
  }
  bool init(bool r) override { setColorDepth(lgfx::color_depth_t::rgb565_2Byte); return lgfx::Panel_FrameBufferBase::init(r); }
  lgfx::color_depth_t setColorDepth(lgfx::color_depth_t) override { _write_depth = _read_depth = lgfx::color_depth_t::rgb565_2Byte; return _write_depth; }
  void setBrightness(uint8_t b) override { s_bright = b; }
  void setSleep(bool f) override { s_sleep = f; }
};

namespace m5gfx {
  M5GFX* M5GFX::_instance = nullptr;
  M5GFX::M5GFX(void) : LGFX_Device() { if (!_instance) _instance = this; }
  void M5GFX::setDetectConfig(const detect_config_t& c) { _detect_config = c; }
  bool M5GFX::init_impl(bool r, bool c) { static Panel_Page p; _board = board_t::board_M5CardputerADV; setPanel(&p); return LGFX_Device::init_impl(r, c); }
  void M5GFX::progressBar(int x, int y, int w, int h, uint8_t v) { drawRect(x, y, w, h, 0x09F1); fillRect(x + 1, y + 1, w * (((float)v) / 100.0f), h - 1, 0x09F1); }
  void M5GFX::pushState(void) { _displayStateStack.push_back({_font, _text_style, _font_metrics, _cursor_x, _cursor_y}); }
  void M5GFX::popState(void) { if (_displayStateStack.empty()) return; auto s = _displayStateStack.back(); _displayStateStack.pop_back(); _font = s.gfxFont; _text_style = s.style; _font_metrics = s.metrics; _cursor_x = s.cursor_x; _cursor_y = s.cursor_y; }
}

m5::M5Unified M5; m5::M5_CARDPUTER M5Cardputer;
void m5::M5Unified::begin() { Display.init(); Display.setRotation(0); Display.setBrightness(180); }
void m5::M5_CARDPUTER::update() { Keyboard.updateKeysState(); }

// ---- Keyboard: 4 rows x 14 columns, one bit per key, set by the page ----
static uint16_t s_rows[4]; 
struct KV { uint8_t a, b; };
static const KV kMap[4][14] = {
  {{'`','~'},{'1','!'},{'2','@'},{'3','#'},{'4','$'},{'5','%'},{'6','^'},{'7','&'},{'8','*'},{'9','('},{'0',')'},{'-','_'},{'=','+'},{KEY_BACKSPACE,KEY_BACKSPACE}},
  {{KEY_TAB,KEY_TAB},{'q','Q'},{'w','W'},{'e','E'},{'r','R'},{'t','T'},{'y','Y'},{'u','U'},{'i','I'},{'o','O'},{'p','P'},{'[','{'},{']','}'},{'\\','|'}},
  {{KEY_FN,KEY_FN},{KEY_LEFT_SHIFT,KEY_LEFT_SHIFT},{'a','A'},{'s','S'},{'d','D'},{'f','F'},{'g','G'},{'h','H'},{'j','J'},{'k','K'},{'l','L'},{';',':'},{'\'','"'},{KEY_ENTER,KEY_ENTER}},
  {{KEY_LEFT_CTRL,KEY_LEFT_CTRL},{KEY_OPT,KEY_OPT},{KEY_LEFT_ALT,KEY_LEFT_ALT},{'z','Z'},{'x','X'},{'c','C'},{'v','V'},{'b','B'},{'n','N'},{'m','M'},{',','<'},{'.','>'},{'/','?'},{' ',' '}}};
extern "C" EMSCRIPTEN_KEEPALIVE void sim_key(int row, int col, int down) { if (row < 0 || row > 3 || col < 0 || col > 13) return; if (down) s_rows[row] |= 1 << col; else s_rows[row] &= ~(1 << col); }
uint8_t Keyboard_Class::isPressed() { uint8_t n = 0; for (auto r : s_rows) n += __builtin_popcount(r); return n; }
bool Keyboard_Class::isChange() { uint8_t n = isPressed(); if (n != last_) { last_ = n; return true; } return false; }
bool Keyboard_Class::isKeyPressed(char c) { for (int r = 0; r < 4; r++) for (int i = 0; i < 14; i++) if ((s_rows[r] >> i & 1) && (kMap[r][i].a == (uint8_t)c || kMap[r][i].b == (uint8_t)c)) return true; return false; }
static uint8_t hidOf(uint8_t c) { if (c >= 'a' && c <= 'z') return c - 'a' + 4; if (c >= '1' && c <= '9') return c - '1' + 0x1e; switch (c) { case '0': return 0x27; case ' ': return 0x2c; case '-': return 0x2d; case '=': return 0x2e; case '[': return 0x2f; case ']': return 0x30; case '\\': return 0x31; case ';': return 0x33; case '\'': return 0x34; case '`': return 0x35; case ',': return 0x36; case '.': return 0x37; case '/': return 0x38; } return 0; }
void Keyboard_Class::updateKeysState() {
  st_ = KeysState();
  auto down = [](int r, int c) { return s_rows[r] >> c & 1; };
  st_.fn = down(2, 0); st_.opt = down(3, 1);
  auto mod = [&](int r, int c, uint8_t k, bool& f) { if (down(r, c)) { f = true; st_.modifiers |= 1 << (k - 0x80); st_.modifier_keys.push_back(k); } };
  mod(3, 0, KEY_LEFT_CTRL, st_.ctrl); mod(2, 1, KEY_LEFT_SHIFT, st_.shift); mod(3, 2, KEY_LEFT_ALT, st_.alt);
  for (int r = 0; r < 4; r++) for (int c = 0; c < 14; c++) {
    if (!down(r, c)) continue; uint8_t k = kMap[r][c].a;
    if ((r == 2 && c < 2) || (r == 3 && c < 3)) continue;
    if (r == 1 && c == 0) { st_.tab = true; st_.hid_keys.push_back(k); continue; }
    if (r == 0 && c == 13) { st_.del = true; st_.hid_keys.push_back(k); continue; }
    if (r == 2 && c == 13) { st_.enter = true; st_.hid_keys.push_back(k); continue; }
    if (k == ' ') st_.space = true;
    if (uint8_t h = hidOf(k)) st_.hid_keys.push_back(h);
    st_.word.push_back((st_.ctrl || st_.shift) ? kMap[r][c].b : k);
  }
}

// ---- Speaker: samples and tones go to WebAudio ----
EM_JS(void, js_tone, (double hz, double ms, double vol), { if (Module.onSimTone) Module.onSimTone(hz, ms, vol); });
EM_JS(void, js_pcm, (const int16_t* p, int n, int rate, int stereo, double vol), { if (Module.onSimPcm) Module.onSimPcm(HEAP16.slice(p >> 1, (p >> 1) + n), rate, stereo, vol); });
static bool s_mute = false; extern "C" EMSCRIPTEN_KEEPALIVE void sim_mute(int m) { s_mute = m; }
void m5::Speaker_Class::setVolume(uint8_t v) { vol_ = v; }
bool m5::Speaker_Class::tone(float hz, uint32_t ms, int, bool) { if (!s_mute) js_tone(hz, ms == 0xFFFFFFFF ? 200 : ms, vol_ / 255.0); return true; }
void m5::Speaker_Class::stop() { until_ = 0; js_tone(0, 0, 0); }
bool m5::Speaker_Class::isPlaying(uint8_t) { return simNowUs() / 1000.0 < until_ - 60; }
bool m5::Speaker_Class::playRaw(const int16_t* d, size_t n, uint32_t rate, bool st, uint32_t, int, bool) {
  double now = simNowUs() / 1000.0, ms = n * 1000.0 / rate / (st ? 2 : 1);
  // The real driver blocks while its two-buffer queue is full; so do we, in virtual time.
  while (until_ - (now = simNowUs() / 1000.0) > 150 && simInTask()) delay(5);
  if (until_ < now) until_ = now; until_ += ms; if (!s_mute) js_pcm(d, n, rate, st, vol_ / 255.0); return true;
}

// ---- IMU: the page sends a tilt, default is flat on the desk ----
static float s_ax = 0, s_ay = 0, s_az = 1; extern "C" EMSCRIPTEN_KEEPALIVE void sim_tilt(float x, float y, float z) { s_ax = x; s_ay = y; s_az = z; }
int m5::IMU_Class::update() { return 7; }
bool m5::IMU_Class::getAccel(float* x, float* y, float* z) { *x = s_ax; *y = s_ay; *z = s_az; return true; }
bool m5::IMU_Class::getGyro(float* x, float* y, float* z) { *x = *y = *z = 0.1f; return true; }
bool m5::IMU_Class::getMag(float* x, float* y, float* z) { *x = 20; *y = 5; *z = -40; return true; }

// ---- Framebuffer export: RGBA for ImageData, brightness applied ----
static uint32_t s_rgba[W * H];
extern "C" EMSCRIPTEN_KEEPALIVE const uint32_t* sim_frame() {
  // The panel's backlight looks bright even at 25 % in real life: map 1..255 to 80..100 %.
  uint32_t k = s_sleep || !s_bright ? 0 : 205 + s_bright * 51 / 255;
  for (int i = 0; i < W * H; i++) { uint16_t p = __builtin_bswap16(s_fb[i]); uint32_t r = p >> 11, g = p >> 5 & 63, b = p & 31; r = (r * 527 + 23) >> 6; g = (g * 259 + 33) >> 6; b = (b * 527 + 23) >> 6; s_rgba[i] = 0xFF000000u | (b * k >> 8) << 16 | (g * k >> 8) << 8 | (r * k >> 8); }
  return s_rgba;
}
