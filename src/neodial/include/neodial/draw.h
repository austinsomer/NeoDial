#pragma once

#include <stdint.h>

#include "gfx/canvas.h"
#include "gfx/font.h"

typedef enum DrawAlign {
    DRAW_LEFT,
    DRAW_CENTER,
    DRAW_RIGHT
} DrawAlign;

typedef struct DrawText {
    const Font *font;
    Color color;
    DrawAlign align;
    int max_width;
    int glide;
} DrawText;

typedef struct DrawPolar {
    int cx;
    int cy;
    int radius;
} DrawPolar;

typedef struct DrawFine {
    int x;
    int y;
} DrawFine;

typedef struct DrawLabel {
    const Font *font;
    Color color;
    int scale;
} DrawLabel;

typedef struct DrawTick {
    int centidegrees;
    int length;
    int thickness;
} DrawTick;

enum {
    DRAW_PIXEL = 256,
    DRAW_FINE = 320
};

int draw_sin(int centidegrees);
int draw_cos(int centidegrees);
Point draw_polar_point(DrawPolar polar, int centidegrees);
DrawFine draw_polar_fine(DrawPolar polar, int centidegrees);
void draw_label(Canvas *canvas, DrawLabel label, DrawFine baseline, const char *text);
void draw_text(Canvas *canvas, DrawText style, Point baseline, const char *text);
int draw_text_hidden(DrawText style, const char *text);
void draw_line(Canvas *canvas, Point from, Point to, Color color);
void draw_thick_line(Canvas *canvas, Point from, Point to, Color color);
void draw_disc(Canvas *canvas, Point centre, int radius_halves, Color color);
void draw_ring(Canvas *canvas, DrawPolar polar, int thickness, Color color);
void draw_round(Canvas *canvas, DrawPolar edge, Color color);
void draw_tick(Canvas *canvas, DrawPolar outer, DrawTick tick, Color color);
void draw_stroke(Canvas *canvas, DrawFine from, DrawFine to, int thickness, Color color);
void draw_dot(Canvas *canvas, Point centre, int radius, Color color);
void draw_pointer_down(Canvas *canvas, Point tip, int half_width, Color color);
void draw_pointer_right(Canvas *canvas, Point tip, int half_height, Color color);
void draw_pill(Canvas *canvas, Rect area, Color color);
enum {
    DRAW_OPAQUE = 255
};

uint8_t draw_alpha(uint8_t alpha);
void draw_veil(Canvas *canvas, Color color, uint8_t alpha);
Color draw_fade(Color background, Color color, uint8_t alpha);
