#pragma once

#include "gfx/canvas.h"
#include "neodial/draw.h"

typedef enum Icon {
    ICON_PLAY,
    ICON_PAUSE,
    ICON_POSITION,
    ICON_QUEUE,
    ICON_HEART,
    ICON_HEART_FULL,
    ICON_BARS,
    ICON_ORDER,
    ICON_SHUFFLE,
    ICON_SHUFFLE_ALBUMS,
    ICON_REPEAT,
    ICON_REPEAT_ONE,
    ICON_COUNT
} Icon;

void icon_draw(Canvas *canvas, Icon icon, DrawFine centre, int side, Color color);
