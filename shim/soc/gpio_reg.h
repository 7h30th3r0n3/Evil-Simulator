#pragma once
#include "gpio_struct.h"
#define GPIO_OUT_W1TS_REG ((uintptr_t)&GPIO.out_w1ts)
#define GPIO_OUT_W1TC_REG ((uintptr_t)&GPIO.out_w1tc)
#define GPIO_OUT1_W1TS_REG ((uintptr_t)&GPIO.out1_w1ts)
#define GPIO_OUT1_W1TC_REG ((uintptr_t)&GPIO.out1_w1tc)
#define GPIO_IN_REG ((uintptr_t)&GPIO.in)
#define GPIO_IN1_REG ((uintptr_t)&GPIO.in1)
#define REG_WRITE(r, v) (*(volatile uint32_t*)(r) = (v))
#define REG_READ(r) (*(volatile uint32_t*)(r))
