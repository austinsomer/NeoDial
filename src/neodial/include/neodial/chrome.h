#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/string_builder.h"
#include "gfx/canvas.h"
#include "neodial/draw.h"
#include "neodial/palette.h"

enum {
    CHROME_STATUS_HEIGHT = 26,
    CHROME_LOW_PERCENT = 10,
    CHROME_TOAST_MS = 1100,
    CHROME_VOLUME_MS = 1200
};

typedef enum ChromePlay {
    CHROME_STOPPED,
    CHROME_PLAYING,
    CHROME_PAUSED
} ChromePlay;

bool chrome_set_status(bool percent, bool plugged, ChromePlay play);
bool chrome_plugged(void);
void chrome_bolt(Canvas *canvas, DrawFine centre, int height, Color color, Color edge);
void chrome_status(Canvas *canvas, const Palette *palette, const char *label, int battery_percent);
void chrome_clock_status(Canvas *canvas, const Palette *palette, const char *clock,
                         int battery_percent);
void chrome_toast(Canvas *canvas, const Palette *palette, const char *text);
void chrome_hold(Canvas *canvas, const Palette *palette, const char *text, int done, int most);
void chrome_volume(Canvas *canvas, const Palette *palette, int level, int most);
void chrome_progress(Canvas *canvas, const Palette *palette, const char *title, const char *detail,
                     int battery_percent);
void chrome_notice(Canvas *canvas, const Palette *palette, const char *title, const char *message,
                   int battery_percent);
void chrome_paragraph(Canvas *canvas, DrawText style, int baseline, int gap, const char *text);

extern const char CHROME_PRODUCT_NAME[];
void chrome_minutes_seconds(char *text, uint32_t milliseconds);
void chrome_append_upper(StringBuilder *builder, const char *text);
