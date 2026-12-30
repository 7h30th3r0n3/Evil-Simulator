#pragma once
#include "etharp.h"
typedef void (*tcpip_callback_fn)(void* ctx);
static inline err_t tcpip_callback(tcpip_callback_fn f, void* c) { f(c); return ERR_OK; }
