#pragma once
#include "lgfx/v1/Bus.hpp"
namespace lgfx { inline namespace v1 {
  // Never instantiated: only here so `gfxbench` can name the type.
  class Bus_SPI : public IBus { public: struct config_t { uint32_t freq_write = 40000000; }; const config_t& config() const { return _cfg; } private: config_t _cfg; };
} }
