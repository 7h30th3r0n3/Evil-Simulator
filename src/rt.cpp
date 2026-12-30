// Virtual clock + cooperative FreeRTOS on Emscripten fibers.
// JS calls sim_tick(ms) once per animation frame. Tasks run until they block (delay, queue,
// semaphore) or burn their slice; time only moves when everybody sleeps, so a test can
// fast-forward minutes in seconds and a busy loop can never freeze the page.
#include "rt.h"
#include <Arduino.h>
#include <emscripten.h>
#include <emscripten/fiber.h>
#include <deque>
#include <list>
#include <map>
#include <string>
#include <vector>
#include <malloc.h>
#include <esp_sleep.h>
#include <esp_task_wdt.h>
#include <esp32-hal-cpu.h>

struct SimTask {
  emscripten_fiber_t fib; std::vector<uint8_t> stack, astack; TaskFunction_t fn = nullptr; void* arg = nullptr;
  std::string name; uint64_t wake = 0; uint32_t notif = 0; bool dead = false, susp = false; UBaseType_t prio = 1;
};
static std::list<SimTask*> s_tasks; static SimTask* s_cur = nullptr; static emscripten_fiber_t s_main; static uint8_t s_mainA[65536];
static uint64_t s_now = 0; static uint32_t s_calls = 0; static double s_sliceT0 = 0; static bool s_rebooting = false;

struct SimJob { uint64_t at; uint32_t every; std::function<void()> fn; };
static std::list<SimJob> s_jobs;
void simAfter(uint32_t ms, std::function<void()> fn) { s_jobs.push_back({s_now + ms * 1000ull, 0, std::move(fn)}); }
void simEvery(uint32_t ms, std::function<void()> fn) { s_jobs.push_back({s_now + ms * 1000ull, ms, std::move(fn)}); }

uint64_t simNowUs() { return s_now; }
bool simInTask() { return s_cur != nullptr; }
EM_JS(void, js_event, (const char* k, const char* t), { if (Module.onSimEvent) Module.onSimEvent(UTF8ToString(k), UTF8ToString(t)); });
void simEvent(const char* k, const char* t) { js_event(k, t); }

static void swapOut() { SimTask* t = s_cur; s_cur = nullptr; emscripten_fiber_swap(&t->fib, &s_main); }
void simYieldUntil(uint64_t us) { if (!s_cur) return; s_cur->wake = us; s_calls = 0; swapOut(); }
// Called from the polling primitives. After enough polls without sleeping, let 1 ms pass.
static inline void pollYield(uint32_t weight) {
  if (!s_cur) return;
  s_calls += weight;
  if (s_calls >= 400 || ((s_calls & 31) == 0 && emscripten_get_now() - s_sliceT0 > 10)) simYieldUntil(s_now + (s_calls >= 400 ? 1000 : 200));
}
static void entry(void* p) { SimTask* t = (SimTask*)p; t->fn(t->arg); t->dead = true; swapOut(); for (;;) swapOut(); }

static BaseType_t mk(TaskFunction_t fn, const char* name, uint32_t stack, void* arg, UBaseType_t prio, TaskHandle_t* out) {
  auto* t = new SimTask; t->fn = fn; t->arg = arg; t->name = name ? name : ""; t->prio = prio; t->wake = s_now;
  size_t n = std::max<size_t>(stack * 6, 196608); t->stack.resize(n + 16); t->astack.resize(131072);
  emscripten_fiber_init(&t->fib, entry, t, (void*)(((uintptr_t)t->stack.data() + 15) & ~(uintptr_t)15), n & ~15u, t->astack.data(), t->astack.size());
  s_tasks.push_back(t); if (out) *out = t; return pdPASS;
}

static void runJobs() {
  for (auto it = s_jobs.begin(); it != s_jobs.end();) {
    if (it->at <= s_now) { auto fn = it->fn; if (it->every) { it->at = s_now + it->every * 1000ull; ++it; } else it = s_jobs.erase(it); fn(); }
    else ++it;
  }
}
static void reap() { for (auto it = s_tasks.begin(); it != s_tasks.end();) { if ((*it)->dead && *it != s_cur) { delete *it; it = s_tasks.erase(it); } else ++it; } }

extern "C" EMSCRIPTEN_KEEPALIVE int sim_tick(double ms, double budgetMs) {
  const uint64_t target = s_now + (uint64_t)(ms * 1000); const double t0 = emscripten_get_now();
  while (!s_rebooting) {
    runJobs(); bool ran = false;
    std::vector<SimTask*> v(s_tasks.begin(), s_tasks.end());
    for (auto* t : v) {
      if (t->dead || t->susp || t->wake > s_now) continue;
      ran = true; s_cur = t; s_calls = 0; s_sliceT0 = emscripten_get_now();
      emscripten_fiber_swap(&s_main, &t->fib); s_cur = nullptr;
      if (emscripten_get_now() - t0 > budgetMs) { reap(); return 1; }
    }
    reap();
    if (ran) continue;
    uint64_t nx = target;
    for (auto* t : s_tasks) if (!t->susp && t->wake < nx) nx = t->wake;
    for (auto& j : s_jobs) if (j.at < nx) nx = j.at;
    if (nx >= target) { s_now = target; break; }
    s_now = nx > s_now ? nx : s_now + 1;
  }
  return s_rebooting ? 2 : 0;
}
extern "C" EMSCRIPTEN_KEEPALIVE double sim_now() { return s_now / 1000.0; }

void setup(); void loop(); void simWorldBegin();
static void loopTask(void*) { setup(); for (;;) { loop(); simYieldUntil(s_now + 1000); } }
extern "C" EMSCRIPTEN_KEEPALIVE void sim_start() {
  emscripten_fiber_init_from_current_context(&s_main, s_mainA, sizeof s_mainA);
  simWorldBegin(); mk(loopTask, "loopTask", 262144, nullptr, 1, nullptr);
}

extern "C" {
unsigned long millis(void) { pollYield(1); return (unsigned long)(s_now / 1000); }
unsigned long micros(void) { pollYield(1); return (unsigned long)(s_now + (s_calls & 1023)); }
void delay(uint32_t ms) { if (s_cur) simYieldUntil(s_now + (ms ? ms * 1000ull : 100)); }
void delayMicroseconds(uint32_t us) { if (us >= 200) simYieldUntil(s_now + us); else pollYield(1); }
void yield(void) { simYieldUntil(s_now + 100); }
int64_t esp_timer_get_time(void) { return s_now; }

BaseType_t xTaskCreatePinnedToCore(TaskFunction_t f, const char* n, uint32_t s, void* a, UBaseType_t p, TaskHandle_t* o, BaseType_t) { return mk(f, n, s, a, p, o); }
BaseType_t xTaskCreate(TaskFunction_t f, const char* n, uint32_t s, void* a, UBaseType_t p, TaskHandle_t* o) { return mk(f, n, s, a, p, o); }
void vTaskDelete(TaskHandle_t t) { if (!t) t = s_cur; if (!t) return; t->dead = true; if (t == s_cur) for (;;) swapOut(); }
void vTaskDelay(TickType_t t) { delay(t); }
void vTaskDelayUntil(TickType_t* p, TickType_t inc) { *p += inc; uint64_t w = *p * 1000ull; simYieldUntil(w > s_now ? w : s_now + 100); }
void vTaskSuspend(TaskHandle_t t) { if (!t) t = s_cur; t->susp = true; if (t == s_cur) swapOut(); }
void vTaskResume(TaskHandle_t t) { if (t) t->susp = false; }
void vTaskPrioritySet(TaskHandle_t t, UBaseType_t p) { if (!t) t = s_cur; if (t) t->prio = p; }
UBaseType_t uxTaskPriorityGet(TaskHandle_t t) { if (!t) t = s_cur; return t ? t->prio : 1; }
TickType_t xTaskGetTickCount(void) { return millis(); }
TaskHandle_t xTaskGetCurrentTaskHandle(void) { return s_cur; }
TaskHandle_t xTaskGetHandle(const char* n) { for (auto* t : s_tasks) if (t->name == n) return t; return nullptr; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 4096; }
char* pcTaskGetName(TaskHandle_t t) { if (!t) t = s_cur; return t ? (char*)t->name.c_str() : (char*)"main"; }
eTaskState eTaskGetState(TaskHandle_t t) { for (auto* x : s_tasks) if (x == t) return t->dead ? eDeleted : t == s_cur ? eRunning : t->wake > s_now ? eBlocked : eReady; return eDeleted; }
uint32_t ulTaskNotifyTake(BaseType_t clear, TickType_t w) { if (!s_cur) return 0; uint64_t end = w == portMAX_DELAY ? ~0ull : s_now + w * 1000ull; while (!s_cur->notif && s_now < end) simYieldUntil(s_now + 1000); uint32_t v = s_cur->notif; if (v) s_cur->notif = clear ? 0 : v - 1; return v; }
BaseType_t xTaskNotifyGive(TaskHandle_t t) { if (t) t->notif++; return pdPASS; }
void vTaskNotifyGiveFromISR(TaskHandle_t t, BaseType_t*) { if (t) t->notif++; }

struct SimQueue { size_t cap, item; std::deque<std::vector<uint8_t>> q; int depth = 0; SimTask* owner = nullptr; bool rec = false; };
QueueHandle_t xQueueCreate(UBaseType_t n, UBaseType_t sz) { auto* q = new SimQueue; q->cap = n; q->item = sz; return q; }
void vQueueDelete(QueueHandle_t q) { delete q; }
static bool waitFor(TickType_t w, const std::function<bool()>& ok) { if (ok()) return true; if (!w || !s_cur) return false; uint64_t end = w == portMAX_DELAY ? ~0ull : s_now + w * 1000ull; while (!ok()) { if (s_now >= end) return false; simYieldUntil(s_now + 1000); } return true; }
static BaseType_t push(QueueHandle_t q, const void* it, TickType_t w, bool front) { if (!q || !waitFor(w, [&] { return q->q.size() < q->cap; })) return pdFALSE; std::vector<uint8_t> v(q->item); if (q->item) memcpy(v.data(), it, q->item); if (front) q->q.push_front(v); else q->q.push_back(v); return pdTRUE; }
BaseType_t xQueueSend(QueueHandle_t q, const void* i, TickType_t w) { return push(q, i, w, false); }
BaseType_t xQueueSendToFront(QueueHandle_t q, const void* i, TickType_t w) { return push(q, i, w, true); }
BaseType_t xQueueSendFromISR(QueueHandle_t q, const void* i, BaseType_t*) { return push(q, i, 0, false); }
BaseType_t xQueueOverwrite(QueueHandle_t q, const void* i) { q->q.clear(); return push(q, i, 0, false); }
BaseType_t xQueueReceive(QueueHandle_t q, void* i, TickType_t w) { if (!q || !waitFor(w, [&] { return !q->q.empty(); })) return pdFALSE; if (i && q->item) memcpy(i, q->q.front().data(), q->item); q->q.pop_front(); return pdTRUE; }
BaseType_t xQueueReceiveFromISR(QueueHandle_t q, void* i, BaseType_t*) { return xQueueReceive(q, i, 0); }
BaseType_t xQueuePeek(QueueHandle_t q, void* i, TickType_t w) { if (!q || !waitFor(w, [&] { return !q->q.empty(); })) return pdFALSE; memcpy(i, q->q.front().data(), q->item); return pdTRUE; }
BaseType_t xQueueReset(QueueHandle_t q) { q->q.clear(); return pdPASS; }
UBaseType_t uxQueueMessagesWaiting(QueueHandle_t q) { return q ? q->q.size() : 0; }
UBaseType_t uxQueueSpacesAvailable(QueueHandle_t q) { return q ? q->cap - q->q.size() : 0; }
SemaphoreHandle_t xSemaphoreCreateBinary(void) { return xQueueCreate(1, 0); }
SemaphoreHandle_t xSemaphoreCreateCounting(UBaseType_t m, UBaseType_t n) { auto* q = xQueueCreate(m, 0); while (n--) push(q, nullptr, 0, false); return q; }
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return xSemaphoreCreateCounting(1, 1); }
SemaphoreHandle_t xSemaphoreCreateRecursiveMutex(void) { auto* q = xSemaphoreCreateMutex(); q->rec = true; return q; }
BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t w) { return xQueueReceive(s, nullptr, w); }
BaseType_t xSemaphoreGive(SemaphoreHandle_t s) { return push(s, nullptr, 0, false); }
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t s, BaseType_t*) { return push(s, nullptr, 0, false); }
BaseType_t xSemaphoreTakeRecursive(SemaphoreHandle_t s, TickType_t w) { if (s->depth && s->owner == s_cur) { s->depth++; return pdTRUE; } if (!xSemaphoreTake(s, w)) return pdFALSE; s->owner = s_cur; s->depth = 1; return pdTRUE; }
BaseType_t xSemaphoreGiveRecursive(SemaphoreHandle_t s) { if (--s->depth <= 0) { s->depth = 0; s->owner = nullptr; xSemaphoreGive(s); } return pdTRUE; }
void vSemaphoreDelete(SemaphoreHandle_t s) { delete s; }

struct esp_timer { esp_timer_create_args_t a; uint64_t at; uint64_t every; bool on; };
static std::list<esp_timer*> s_timers;
static void timersTick() { for (auto* t : std::vector<esp_timer*>(s_timers.begin(), s_timers.end())) if (t->on && t->at <= s_now) { if (t->every) t->at = s_now + t->every; else t->on = false; t->a.callback(t->a.arg); } }
esp_err_t esp_timer_create(const esp_timer_create_args_t* a, esp_timer_handle_t* o) { static bool hooked = false; if (!hooked) { hooked = true; simEvery(1, timersTick); } *o = new esp_timer{*a, 0, 0, false}; s_timers.push_back(*o); return ESP_OK; }
esp_err_t esp_timer_start_periodic(esp_timer_handle_t t, uint64_t us) { t->every = us; t->at = s_now + us; t->on = true; return ESP_OK; }
esp_err_t esp_timer_start_once(esp_timer_handle_t t, uint64_t us) { t->every = 0; t->at = s_now + us; t->on = true; return ESP_OK; }
esp_err_t esp_timer_stop(esp_timer_handle_t t) { t->on = false; return ESP_OK; }
esp_err_t esp_timer_delete(esp_timer_handle_t t) { s_timers.remove(t); delete t; return ESP_OK; }

uint8_t simPins[64];
static std::map<int, std::function<void()>> s_isr;
void simPinWritten(uint8_t pin, uint8_t v);
int simPinRead(uint8_t pin);
void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t p, uint8_t v) { if (p < 64) { simPins[p] = v; simPinWritten(p, v); } }
int digitalRead(uint8_t p) { pollYield(1); return p < 64 ? simPinRead(p) : 0; }
uint16_t analogRead(uint8_t) { return 1800 + esp_random() % 60; }
uint32_t analogReadMilliVolts(uint8_t) { return 1650; }
void attachInterrupt(uint8_t p, void (*h)(void), int) { s_isr[p] = h; }
void attachInterruptArg(uint8_t p, void (*h)(void*), void* a, int) { s_isr[p] = [h, a] { h(a); }; }
void detachInterrupt(uint8_t p) { s_isr.erase(p); }
bool ledcAttach(uint8_t, uint32_t, uint8_t) { return true; }
bool ledcWrite(uint8_t, uint32_t) { return true; }
bool ledcDetach(uint8_t) { return true; }
uint32_t ledcWriteTone(uint8_t, uint32_t f) { return f; }
void neopixelWrite(uint8_t, uint8_t r, uint8_t g, uint8_t b) { char t[16]; snprintf(t, sizeof t, "%d,%d,%d", r, g, b); simEvent("led", t); }
static uint32_t s_mhz = 240;
bool setCpuFrequencyMhz(uint32_t m) { s_mhz = m; return true; }
uint32_t getCpuFrequencyMhz(void) { return s_mhz; }
uint32_t getXtalFrequencyMhz(void) { return 40; }
uint32_t getApbFrequency(void) { return 80000000; }
void configTime(long, int, const char*, const char*, const char*) {}
void configTzTime(const char* tz, const char*, const char*, const char*) { setenv("TZ", tz, 1); tzset(); }
bool getLocalTime(struct tm* i, uint32_t) { time_t t = time(nullptr); localtime_r(&t, i); return true; }
float temperatureRead(void) { return 46.5f; }

static uint32_t s_rng = 0x1234567;
uint32_t esp_random(void) { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }
void esp_fill_random(void* b, size_t n) { auto* p = (uint8_t*)b; while (n--) *p++ = esp_random() >> 11; }
EMSCRIPTEN_KEEPALIVE void sim_seed(uint32_t s) { s_rng = s ? s : 1; }
void esp_restart(void) { s_rebooting = true; simEvent("reboot", ""); if (s_cur) for (;;) swapOut(); }
void esp_deep_sleep_start(void) { simEvent("sleep", ""); if (s_cur) { s_cur->susp = true; for (;;) swapOut(); } }
static uint64_t s_sleepUs = 1000000;
esp_err_t esp_sleep_enable_timer_wakeup(uint64_t us) { s_sleepUs = us; return ESP_OK; }
esp_err_t esp_light_sleep_start(void) { simYieldUntil(s_now + s_sleepUs); return ESP_OK; }
esp_reset_reason_t esp_reset_reason(void) { return ESP_RST_POWERON; }
// The ESP32-S3 has ~320 KB; report what a real Cardputer reports at the menu, minus the
// modules' own allocations, so "low memory" code paths behave as on hardware.
static size_t s_base = 0;
static size_t freeNow() { struct mallinfo m = mallinfo(); if (!s_base) s_base = m.uordblks; long used = (long)m.uordblks - (long)s_base; long f = 172000 - used / 8; return f < 60000 ? 60000 : f; }
uint32_t esp_get_free_heap_size(void) { return freeNow(); }
uint32_t esp_get_minimum_free_heap_size(void) { return 58000; }
size_t heap_caps_get_free_size(uint32_t c) { return (c & MALLOC_CAP_SPIRAM) ? 0 : freeNow(); }
size_t heap_caps_get_largest_free_block(uint32_t c) { return (c & MALLOC_CAP_SPIRAM) ? 0 : std::min<size_t>(110580, freeNow() * 2 / 3); }
size_t heap_caps_get_minimum_free_size(uint32_t) { return 58000; }
size_t heap_caps_get_total_size(uint32_t c) { return (c & MALLOC_CAP_SPIRAM) ? 0 : 327680; }
static const uint8_t kMac[6] = {0x34, 0xB7, 0xDA, 0x5E, 0x71, 0x10};
esp_err_t esp_read_mac(uint8_t* m, esp_mac_type_t t) { memcpy(m, kMac, 6); m[5] += (int)t; return ESP_OK; }
esp_err_t esp_efuse_mac_get_default(uint8_t* m) { memcpy(m, kMac, 6); return ESP_OK; }
esp_err_t esp_base_mac_addr_set(const uint8_t*) { return ESP_OK; }
esp_err_t esp_task_wdt_reset(void) { pollYield(20); return ESP_OK; }
esp_err_t esp_task_wdt_status(void*) { return ESP_OK; }
}  // extern "C"

unsigned long pulseIn(uint8_t, uint8_t, unsigned long) { return 0; }
void disableCore0WDT() {} void enableCore0WDT() {} void disableCore1WDT() {} void enableCore1WDT() {} void disableLoopWDT() {} void enableLoopWDT() {}
long random(long n) { return n > 0 ? (long)(esp_random() % (uint32_t)n) : 0; }
long random(long a, long b) { return a >= b ? a : a + random(b - a); }
void randomSeed(unsigned long s) { if (s) s_rng = s; }
long map(long x, long a, long b, long c, long d) { return b == a ? c : (x - a) * (d - c) / (b - a) + c; }
uint16_t makeWord(uint16_t w) { return w; } uint16_t makeWord(byte h, byte l) { return (h << 8) | l; }

EspClass ESP;
void EspClass::restart() { esp_restart(); }
uint32_t EspClass::getFreeHeap() { return freeNow(); } uint32_t EspClass::getMinFreeHeap() { return 58000; } uint32_t EspClass::getMaxAllocHeap() { return heap_caps_get_largest_free_block(0); }
uint32_t EspClass::getCpuFreqMHz() { return s_mhz; } uint32_t EspClass::getCycleCount() { return (uint32_t)(s_now * s_mhz) + (++s_calls) * 40; }
uint64_t EspClass::getEfuseMac() { uint64_t v = 0; memcpy(&v, kMac, 6); return v; }
extern "C" const char* esp_err_to_name(esp_err_t e) { return e == ESP_OK ? "ESP_OK" : "ESP_FAIL"; }
#include <sys/time.h>
extern "C" {
char* itoa(int v, char* s, int b) { if (b == 10) { sprintf(s, "%d", v); return s; } return utoa((unsigned)v, s, b); }
char* utoa(unsigned v, char* s, int b) { char t[34]; int n = 0; do { int d = v % b; t[n++] = d < 10 ? '0' + d : 'a' + d - 10; v /= b; } while (v); for (int i = 0; i < n; i++) s[i] = t[n - 1 - i]; s[n] = 0; return s; }
int settimeofday(const struct timeval*, const struct timezone*) { return 0; }
int mbedtls_hardware_poll(void*, unsigned char* o, size_t n, size_t* l) { esp_fill_random(o, n); *l = n; return 0; }
}
extern std::string simModuleName;
void simKeysClear(); void simModule(const char* n) { simKeysClear(); simModuleName = n ? n : ""; simEvent("module", n ? n : ""); }
// libc's fsync suspends the whole program through Asyncify, which would break the fibers. Files live in memory: nothing to sync.
extern "C" { int fsync(int) { return 0; } int fdatasync(int) { return 0; } }

// Used by the simulated Sub-GHz receiver: let time pass between two edges, then fire the pin interrupt.
void simAdvanceUs(uint32_t us) { s_now += us; }
bool simIrq(uint8_t pin) { auto it = s_isr.find(pin); if (it == s_isr.end()) return false; it->second(); return true; }
bool simIrqArmed(uint8_t pin) { auto it = s_isr.find(pin); return it != s_isr.end(); }
std::string simModuleName;
