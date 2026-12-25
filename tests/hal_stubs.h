#pragma once

#include <stdint.h>

typedef void (*StubListen)(int16_t *mono, uint32_t count, uint32_t rate);

void stub_listen(StubListen source);
