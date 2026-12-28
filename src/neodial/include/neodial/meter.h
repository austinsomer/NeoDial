#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/canvas.h"
#include "neodial/palette.h"

enum {
    METER_BANDS = 24,
    METER_ROWS = 18,
    METER_ROW_ONE = 16,
    METER_PERIOD_MS = 40
};

typedef struct Meter {
    uint16_t level[METER_BANDS];
    uint16_t peak[METER_BANDS];
    uint8_t hold[METER_BANDS];
    uint32_t stepped_ms;
    bool lit;
} Meter;

typedef struct MeterPlace {
    int top;
    int rows;
} MeterPlace;

bool meter_step(Meter *meter, bool playing, uint32_t now_ms);
void meter_draw(Canvas *canvas, const Meter *meter, const Palette *palette, MeterPlace place);
void meter_draw_progress(Canvas *canvas, Rect area, int played, const Palette *palette);
void meter_draw_bar(Canvas *canvas, Rect area, int played, const Palette *palette);
