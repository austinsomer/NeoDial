#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/block_image.h"
#include "gfx/canvas.h"

typedef struct CoverArt {
    BlockImage image;
    bool present;
    Color placeholder;
} CoverArt;

typedef struct CoverFade {
    int clear_y;
    int solid_y;
    int strength;
    Color color;
} CoverFade;

typedef struct ProgressStyle {
    Color played;
    Color unplayed;
    Color playhead;
} ProgressStyle;

Color cover_placeholder_color(uint32_t seed);
void cover_draw(Canvas *canvas, CoverArt art, Point centre, int side);
void cover_fade(Canvas *canvas, CoverFade fade);
void cover_fade_status(Canvas *canvas, Color color, int strength);
void cover_dim(Canvas *canvas, Color color, int strength);
void cover_progress_draw(Canvas *canvas, Rect area, uint32_t position, uint32_t length,
                         ProgressStyle style);
