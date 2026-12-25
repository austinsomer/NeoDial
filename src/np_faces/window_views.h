#pragma once

#include "neodial/lock_view.h"
#include "neodial/meter.h"

void window_draw_meter(Canvas *canvas, const Meter *meter, const Palette *palette,
                       MeterPlace place);
void window_draw_lock(Canvas *canvas, const LockLook *look);
