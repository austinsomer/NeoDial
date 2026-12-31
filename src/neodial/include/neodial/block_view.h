#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/canvas.h"
#include "neodial/palette.h"

enum {
    BLOCK_INTRO_MS = 1400,
    BLOCK_SAFE_MS = 900,
    UPDATE_NO_NUMBER = -1
};

typedef struct UpdateLook {
    const char *title;
    const char *note;
    int permille;
} UpdateLook;

typedef struct UsbLook {
    const char *title;
    const char *note;
    int battery_percent;
    int energy;
    bool connected;
    uint32_t connected_ms;
    uint32_t now_ms;
} UsbLook;

typedef struct SafeLook {
    const char *title;
    const char *note;
    int battery_percent;
    uint32_t elapsed_ms;
} SafeLook;

void block_loading_draw(Canvas *canvas, const Palette *palette, int loaded);
void block_intro_draw(Canvas *canvas, const Palette *palette, uint32_t elapsed_ms);
void block_name_draw(Canvas *canvas, const Palette *palette, const char *caption);
void block_update_draw(Canvas *canvas, const Palette *palette, const UpdateLook *look);
void block_usb_draw(Canvas *canvas, const Palette *palette, const UsbLook *look);
void block_safe_draw(Canvas *canvas, const Palette *palette, const SafeLook *look);
