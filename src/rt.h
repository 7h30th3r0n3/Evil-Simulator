#pragma once
// Simulator core: virtual clock and cooperative scheduler.
#include <stdint.h>
#include <functional>
uint64_t simNowUs();
void simYieldUntil(uint64_t us);     // current task sleeps; no-op outside a task
bool simInTask();
// Run fn from the scheduler (not from inside a module) at a given delay; used by the fake world.
void simAfter(uint32_t ms, std::function<void()> fn);
void simEvery(uint32_t ms, std::function<void()> fn);
void simEvent(const char* kind, const char* text);   // tell the page (LED, USB typing, radio...)
extern "C" uint8_t simPins[64];
