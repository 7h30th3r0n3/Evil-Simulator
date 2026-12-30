#pragma once
#include <stdint.h>
typedef volatile struct gpio_dev_s { uint32_t out_w1ts, out_w1tc, in; union { struct { uint32_t data; }; uint32_t val; } out1_w1ts, out1_w1tc, in1, out1, enable1_w1ts, enable1_w1tc; uint32_t out, enable_w1ts, enable_w1tc; } gpio_dev_t;
extern gpio_dev_t GPIO;
