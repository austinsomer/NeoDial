#pragma once

#include <stdint.h>

#include "gfx/canvas.h"
#include "neodial/palette.h"

enum {
    BLOCK_INTRO_MS = 1400,
    UPDATE_NO_NUMBER = -1
};

typedef struct UpdateLook {
    const char *title;
    const char *note;
    int permille;
    uint32_t now_ms;
} UpdateLook;

void block_loading_draw(Canvas *canvas, const Palette *palette, int loaded);
void block_intro_draw(Canvas *canvas, const Palette *palette, uint32_t elapsed_ms);
void block_name_draw(Canvas *canvas, const Palette *palette, const char *caption);
void block_update_draw(Canvas *canvas, const Palette *palette, const UpdateLook *look);
