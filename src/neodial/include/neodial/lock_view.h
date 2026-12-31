#pragma once

#include <stdbool.h>

#include "gfx/canvas.h"
#include "neodial/cover.h"
#include "neodial/meter.h"
#include "neodial/palette.h"

typedef struct LockLook {
    const Palette *palette;
    const Meter *meter;
    const char *heading;
    const char *clock;
    const char *title;
    const char *detail;
    CoverArt art;
    int battery_percent;
    int32_t unlock;
    bool spectrum;
    bool charge;
    const char *charge_note;
} LockLook;

void lock_view_draw(Canvas *canvas, const LockLook *look);
