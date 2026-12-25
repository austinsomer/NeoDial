#pragma once

#include <stdbool.h>

#include "gfx/font.h"
#include "neodial/lock_view.h"
#include "neodial/meter.h"

typedef struct NeoDialWindow {
    const Font *medium_24;
    void (*draw_meter)(Canvas *canvas, const Meter *meter, const Palette *palette,
                       MeterPlace place);
    void (*draw_lock)(Canvas *canvas, const LockLook *look);
} NeoDialWindow;

const NeoDialWindow *window_load(void);
void window_follow(const NeoDialWindow *window);
bool window_ready(void);
const NeoDialWindow *window_current(void);
const Font *window_font_medium_24(void);

#define FONT_NEODIAL_MEDIUM_24 (*window_font_medium_24())
