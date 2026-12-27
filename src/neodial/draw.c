#include "neodial/draw.h"

#include <stdbool.h>
#include <stddef.h>

#include "core/utf8.h"
#include "gfx/text.h"

enum {
    OVERHANG = 8,
    FADE_WIDTH = 18,
    TRIG_ONE = 32767,
    TRIG_STEP = 50,
    TRIG_ENTRIES = 9000 / TRIG_STEP + 1,
    HALF_PIXEL = DRAW_PIXEL / 2,
    TRIG_TO_PIXEL_SHIFT = 7
};

static const int16_t SINE_TABLE[TRIG_ENTRIES] = {
    0,     286,   572,   858,   1144,  1429,  1715,  2000,  2286,  2571,  2856,  3141,  3425,
    3709,  3993,  4277,  4560,  4843,  5126,  5408,  5690,  5971,  6252,  6533,  6813,  7092,
    7371,  7649,  7927,  8204,  8481,  8757,  9032,  9306,  9580,  9853,  10126, 10397, 10668,
    10938, 11207, 11475, 11743, 12009, 12275, 12539, 12803, 13066, 13328, 13588, 13848, 14107,
    14364, 14621, 14876, 15130, 15383, 15635, 15886, 16135, 16383, 16631, 16876, 17121, 17364,
    17606, 17846, 18085, 18323, 18559, 18794, 19028, 19260, 19491, 19720, 19947, 20173, 20398,
    20621, 20842, 21062, 21280, 21497, 21712, 21925, 22137, 22347, 22555, 22762, 22967, 23170,
    23371, 23571, 23768, 23964, 24158, 24351, 24541, 24730, 24916, 25101, 25284, 25465, 25644,
    25821, 25996, 26169, 26340, 26509, 26676, 26841, 27004, 27165, 27324, 27481, 27635, 27788,
    27938, 28087, 28233, 28377, 28519, 28659, 28796, 28932, 29065, 29196, 29324, 29451, 29575,
    29697, 29817, 29934, 30049, 30162, 30273, 30381, 30487, 30591, 30692, 30791, 30888, 30982,
    31074, 31163, 31250, 31335, 31418, 31498, 31575, 31650, 31723, 31794, 31862, 31927, 31990,
    32051, 32109, 32165, 32218, 32269, 32318, 32364, 32407, 32448, 32487, 32523, 32556, 32587,
    32616, 32642, 32666, 32687, 32706, 32722, 32736, 32747, 32756, 32762, 32766, 32767,
};

static int quarter_sine(int centidegrees)
{
    int index = centidegrees / TRIG_STEP;
    int within = centidegrees % TRIG_STEP;
    if (index >= TRIG_ENTRIES - 1) {
        return SINE_TABLE[TRIG_ENTRIES - 1];
    }
    int low = SINE_TABLE[index];
    int high = SINE_TABLE[index + 1];
    return low + (high - low) * within / TRIG_STEP;
}

int draw_sin(int centidegrees)
{
    int angle = ((centidegrees % 36000) + 36000) % 36000;
    if (angle <= 9000) {
        return quarter_sine(angle);
    }
    if (angle <= 18000) {
        return quarter_sine(18000 - angle);
    }
    if (angle <= 27000) {
        return -quarter_sine(angle - 18000);
    }
    return -quarter_sine(36000 - angle);
}

int draw_cos(int centidegrees)
{
    return draw_sin(centidegrees + 9000);
}

Point draw_polar_point(DrawPolar polar, int centidegrees)
{
    int x = polar.cx + (polar.radius * draw_sin(centidegrees) + TRIG_ONE / 2) / TRIG_ONE;
    int y = polar.cy - (polar.radius * draw_cos(centidegrees) + TRIG_ONE / 2) / TRIG_ONE;
    return (Point){x, y};
}

static int smaller(int first, int second)
{
    return first < second ? first : second;
}

static int start_x(const Font *font, DrawText style, Point baseline, const char *text)
{
    int width = text_width(font, text);
    if (style.max_width > 0 && width > style.max_width) {
        width = style.max_width;
    }
    if (style.align == DRAW_CENTER) {
        return baseline.x - width / 2;
    }
    return style.align == DRAW_RIGHT ? baseline.x - width : baseline.x;
}

static bool misses(const Canvas *canvas, const Font *font, int baseline)
{
    return baseline - font->ascent - OVERHANG >= canvas->clip.y + canvas->clip.height ||
           baseline + font->descent + OVERHANG <= canvas->clip.y;
}

int draw_text_hidden(DrawText style, const char *text)
{
    int hidden = style.max_width > 0 ? text_width(style.font, text) - style.max_width : 0;
    return hidden > 0 ? hidden : 0;
}

typedef struct Fade {
    Rect area;
    int edge;
    int inward;
} Fade;

static void draw_faded(Canvas *canvas, TextStyle style, Point pen, const char *text, Fade fade)
{
    Rect clip = rect_intersection(fade.area, canvas->clip);
    if (rect_is_empty(clip)) {
        return;
    }
    const char *cursor = text;
    for (uint32_t letter = utf8_next(&cursor); letter != 0; letter = utf8_next(&cursor)) {
        const Glyph *glyph = font_find_glyph(style.font, letter);
        if (glyph == NULL) {
            continue;
        }
        Rect area = {pen.x + glyph->left, pen.y - glyph->top, glyph->width, glyph->height};
        Rect visible = rect_intersection(area, clip);
        const uint8_t *bitmap =
            rect_is_empty(visible) ? NULL : font_glyph_bitmap(style.font, glyph);
        for (int y = visible.y; y < visible.y + visible.height; y++) {
            for (int x = visible.x; x < visible.x + visible.width; x++) {
                int level = font_bitmap_level(bitmap, glyph, x - area.x, y - area.y);
                int shown = level * (x - fade.edge) * fade.inward / (FADE_WIDTH + 1);
                canvas_blend_pixel(canvas, (Point){x, y}, style.color, (uint8_t)shown);
            }
        }
        pen.x += glyph->advance;
    }
}

void draw_text(Canvas *canvas, DrawText style, Point baseline, const char *text)
{
    if (misses(canvas, style.font, baseline.y)) {
        return;
    }
    TextStyle text_style = {.font = style.font, .color = style.color};
    Point pen = {start_x(style.font, style, baseline, text), baseline.y};
    if (style.max_width <= 0) {
        text_draw(canvas, text_style, pen, text);
        return;
    }
    int hidden = draw_text_hidden(style, text);
    if (hidden == 0) {
        text_draw(canvas, text_style, pen, text);
        return;
    }
    int glide = smaller(style.glide > 0 ? style.glide : 0, hidden);
    Rect area = {pen.x, baseline.y - style.font->ascent - OVERHANG, style.max_width,
                 font_line_height(style.font) + 2 * OVERHANG};
    pen.x -= glide;
    int left = smaller(glide, FADE_WIDTH);
    int right = smaller(hidden - glide, FADE_WIDTH);
    Rect middle = {area.x + left, area.y, area.width - left - right, area.height};
    Canvas clear = canvas_clipped(canvas, middle);
    text_draw(&clear, text_style, pen, text);
    Rect start = {area.x, area.y, left, area.height};
    draw_faded(canvas, text_style, pen, text, (Fade){start, area.x - 1, 1});
    Rect end = {area.x + area.width - right, area.y, right, area.height};
    draw_faded(canvas, text_style, pen, text, (Fade){end, area.x + area.width, -1});
}

static int magnitude(int value)
{
    return value < 0 ? -value : value;
}

static int rows_away(const Canvas *canvas, int top, int bottom)
{
    int last = canvas->clip.y + canvas->clip.height - 1;
    if (bottom < canvas->clip.y) {
        return canvas->clip.y - bottom;
    }
    return top > last ? top - last : 0;
}

static void plot(Canvas *canvas, int x, int y, Color color)
{
    canvas_fill_rect(canvas, (Rect){x, y, 1, 1}, color);
}

void draw_line(Canvas *canvas, Point from, Point to, Color color)
{
    bool down = from.y < to.y;
    if (rows_away(canvas, down ? from.y : to.y, down ? to.y : from.y) > 0) {
        return;
    }
    int dx = magnitude(to.x - from.x);
    int dy = -magnitude(to.y - from.y);
    int step_x = from.x < to.x ? 1 : -1;
    int step_y = from.y < to.y ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        plot(canvas, from.x, from.y, color);
        if (from.x == to.x && from.y == to.y) {
            return;
        }
        int doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            from.x += step_x;
        }
        if (doubled <= dx) {
            error += dx;
            from.y += step_y;
        }
    }
}

void draw_thick_line(Canvas *canvas, Point from, Point to, Color color)
{
    draw_line(canvas, from, to, color);
    bool steep = magnitude(to.y - from.y) > magnitude(to.x - from.x);
    Point shift = steep ? (Point){1, 0} : (Point){0, 1};
    draw_line(canvas, (Point){from.x + shift.x, from.y + shift.y},
              (Point){to.x + shift.x, to.y + shift.y}, color);
}

void draw_disc(Canvas *canvas, Point centre, int radius_halves, Color color)
{
    int reach = radius_halves / 2;
    int limit = radius_halves * radius_halves;
    if (rows_away(canvas, centre.y - reach, centre.y + reach) > 0) {
        return;
    }
    int across = 0;
    for (int dy = -reach; dy <= reach; dy++) {
        while (4 * ((across + 1) * (across + 1) + dy * dy) <= limit) {
            across++;
        }
        while (across > 0 && 4 * (across * across + dy * dy) > limit) {
            across--;
        }
        canvas_fill_rect(canvas, (Rect){centre.x - across, centre.y + dy, 2 * across + 1, 1},
                         color);
    }
}

static void blend(Canvas *canvas, Point point, Color color, int coverage)
{
    if (coverage <= 0) {
        return;
    }
    int whole = smaller(coverage, DRAW_PIXEL);
    canvas_blend_pixel(canvas, point, color,
                       (uint8_t)((whole * COLOR_ALPHA_OPAQUE + HALF_PIXEL) / DRAW_PIXEL));
}

static int past_ring(int dx, int dy, int radius)
{
    return (dx * dx + dy * dy - radius * radius) * HALF_PIXEL / radius;
}

void draw_ring(Canvas *canvas, DrawPolar polar, int thickness, Color color)
{
    int edge = thickness / 2 + HALF_PIXEL;
    int margin = edge / DRAW_PIXEL + 1;
    int outer = polar.radius + margin;
    int first = canvas->clip.y > polar.cy - outer ? canvas->clip.y : polar.cy - outer;
    int last = smaller(canvas->clip.y + canvas->clip.height - 1, polar.cy + outer);
    int reach = outer;
    for (int y = first; y <= last; y++) {
        int dy = y - polar.cy;
        while (reach < outer && (reach + 1) * (reach + 1) + dy * dy <= outer * outer) {
            reach++;
        }
        while (reach > 0 && reach * reach + dy * dy > outer * outer) {
            reach--;
        }
        for (int dx = reach; dx >= 0; dx--) {
            int past = past_ring(dx, dy, polar.radius);
            if (past <= -edge) {
                break;
            }
            int coverage = edge - magnitude(past);
            blend(canvas, (Point){polar.cx + dx, y}, color, coverage);
            if (dx > 0) {
                blend(canvas, (Point){polar.cx - dx, y}, color, coverage);
            }
        }
    }
}

void draw_round(Canvas *canvas, DrawPolar edge, Color color)
{
    if (edge.radius <= 0) {
        return;
    }
    draw_disc(canvas, (Point){edge.cx, edge.cy}, 2 * edge.radius, color);
    draw_ring(canvas, edge, DRAW_PIXEL, color);
}

void draw_tick(Canvas *canvas, DrawPolar outer, DrawTick tick, Color color)
{
    DrawPolar inner = {outer.cx, outer.cy, outer.radius - tick.length};
    Point from = draw_polar_point(outer, tick.centidegrees);
    Point to = draw_polar_point(inner, tick.centidegrees);
    int edge = tick.thickness / 2 + HALF_PIXEL;
    int margin = edge / DRAW_PIXEL + 1;
    int top = smaller(from.y, to.y) - margin;
    int bottom = from.y + to.y - smaller(from.y, to.y) + margin;
    if (rows_away(canvas, top, bottom) > 0) {
        return;
    }
    int left = smaller(from.x, to.x) - margin;
    int right = from.x + to.x - smaller(from.x, to.x) + margin;
    int sine = draw_sin(tick.centidegrees);
    int cosine = draw_cos(tick.centidegrees);
    for (int y = top; y <= bottom; y++) {
        for (int x = left; x <= right; x++) {
            int dx = x - outer.cx;
            int dy = y - outer.cy;
            int along = (dx * sine - dy * cosine) >> TRIG_TO_PIXEL_SHIFT;
            int aside = (dx * cosine + dy * sine) >> TRIG_TO_PIXEL_SHIFT;
            int ends =
                smaller(along - inner.radius * DRAW_PIXEL, outer.radius * DRAW_PIXEL - along);
            int across = smaller(edge - magnitude(aside), DRAW_PIXEL);
            int length = smaller(ends + HALF_PIXEL, DRAW_PIXEL);
            if (across > 0 && length > 0) {
                blend(canvas, (Point){x, y}, color, across * length / DRAW_PIXEL);
            }
        }
    }
}

DrawFine draw_polar_fine(DrawPolar polar, int centidegrees)
{
    int across = polar.radius * draw_sin(centidegrees) >> TRIG_TO_PIXEL_SHIFT;
    int up = polar.radius * draw_cos(centidegrees) >> TRIG_TO_PIXEL_SHIFT;
    return (DrawFine){polar.cx * DRAW_PIXEL + across, polar.cy * DRAW_PIXEL - up};
}

typedef struct Reach {
    int first;
    int last;
    int start;
} Reach;

static Reach reach_of(int target, int origin, int scale, int count)
{
    int start = (target * DRAW_PIXEL - origin) * DRAW_PIXEL / scale;
    int end = start + DRAW_PIXEL * DRAW_PIXEL / scale;
    int first = start < 0 ? 0 : start / DRAW_PIXEL;
    return (Reach){first, smaller((end - 1) / DRAW_PIXEL, count - 1), start};
}

static int share(Reach reach, int step, int index)
{
    int from = index * DRAW_PIXEL - reach.start;
    int to = smaller(from + DRAW_PIXEL, step);
    return to - (from > 0 ? from : 0);
}

static void draw_scaled_glyph(Canvas *canvas, DrawLabel label, const Glyph *glyph, DrawFine pen)
{
    int left = pen.x + glyph->left * label.scale;
    int top = pen.y - glyph->top * label.scale;
    int step = DRAW_PIXEL * DRAW_PIXEL / label.scale;
    Rect area = {left / DRAW_PIXEL, top / DRAW_PIXEL,
                 (glyph->width * label.scale + DRAW_PIXEL - 1) / DRAW_PIXEL + 1,
                 (glyph->height * label.scale + DRAW_PIXEL - 1) / DRAW_PIXEL + 1};
    Rect visible = rect_intersection(area, canvas->clip);
    const uint8_t *bitmap = font_glyph_bitmap(label.font, glyph);
    for (int y = visible.y; y < visible.y + visible.height; y++) {
        Reach rows = reach_of(y, top, label.scale, glyph->height);
        for (int x = visible.x; x < visible.x + visible.width; x++) {
            Reach columns = reach_of(x, left, label.scale, glyph->width);
            int ink = 0;
            for (int row = rows.first; row <= rows.last; row++) {
                int line = 0;
                for (int column = columns.first; column <= columns.last; column++) {
                    line += font_bitmap_level(bitmap, glyph, column, row) *
                            share(columns, step, column);
                }
                ink += line * share(rows, step, row);
            }
            int level = smaller((ink + step * step / 2) / (step * step), COLOR_ALPHA_OPAQUE);
            if (level > 0) {
                canvas_blend_pixel(canvas, (Point){x, y}, label.color, (uint8_t)level);
            }
        }
    }
}

void draw_label(Canvas *canvas, DrawLabel label, DrawFine baseline, const char *text)
{
    if (misses(canvas, label.font, baseline.y / DRAW_PIXEL)) {
        return;
    }
    DrawFine pen = {baseline.x - text_width(label.font, text) / 2 * label.scale, baseline.y};
    const char *cursor = text;
    for (uint32_t letter = utf8_next(&cursor); letter != 0; letter = utf8_next(&cursor)) {
        const Glyph *glyph = font_find_glyph(label.font, letter);
        if (glyph != NULL) {
            draw_scaled_glyph(canvas, label, glyph, pen);
            pen.x += glyph->advance * label.scale;
        }
    }
}

static int root(int value)
{
    int result = 0;
    for (int bit = 1 << 14; bit > 0; bit >>= 1) {
        if ((result + bit) * (result + bit) <= value) {
            result += bit;
        }
    }
    return result;
}

static int clamped(int value, int low, int high)
{
    return value < low ? low : smaller(value, high);
}

static int floor_pixel(int fine)
{
    return fine >= 0 ? fine / DRAW_PIXEL : -((DRAW_PIXEL - 1 - fine) / DRAW_PIXEL);
}

void draw_stroke(Canvas *canvas, DrawFine from, DrawFine to, int thickness, Color color)
{
    int edge = thickness / 2 + HALF_PIXEL;
    int top = floor_pixel(smaller(from.y, to.y) - edge);
    int bottom = floor_pixel(from.y + to.y - smaller(from.y, to.y) + edge) + 1;
    if (rows_away(canvas, top, bottom) > 0) {
        return;
    }
    int left = floor_pixel(smaller(from.x, to.x) - edge);
    int right = floor_pixel(from.x + to.x - smaller(from.x, to.x) + edge) + 1;
    int run = to.x - from.x;
    int rise = to.y - from.y;
    int length = (run * run + rise * rise) / DRAW_PIXEL;
    for (int y = top; y <= bottom; y++) {
        for (int x = left; x <= right; x++) {
            int dx = x * DRAW_PIXEL - from.x;
            int dy = y * DRAW_PIXEL - from.y;
            int along = length > 0 ? clamped((dx * run + dy * rise) / length, 0, DRAW_PIXEL) : 0;
            dx -= along * run / DRAW_PIXEL;
            dy -= along * rise / DRAW_PIXEL;
            int square = dx * dx + dy * dy;
            if (square < edge * edge) {
                blend(canvas, (Point){x, y}, color, edge - root(square));
            }
        }
    }
}

void draw_dot(Canvas *canvas, Point centre, int radius, Color color)
{
    int reach = radius / DRAW_PIXEL + 1;
    for (int dy = -reach; dy <= reach; dy++) {
        for (int dx = -reach; dx <= reach; dx++) {
            int square = (dx * dx + dy * dy) * DRAW_PIXEL * DRAW_PIXEL;
            int past = (square - radius * radius) / (2 * radius);
            blend(canvas, (Point){centre.x + dx, centre.y + dy}, color, HALF_PIXEL - past);
        }
    }
}

void draw_pointer_down(Canvas *canvas, Point tip, int half_width, Color color)
{
    int height = half_width + half_width / 3;
    for (int row = 0; row <= height; row++) {
        int exact = row * half_width * DRAW_PIXEL / height;
        int reach = exact / DRAW_PIXEL;
        int y = tip.y - row;
        canvas_fill_rect(canvas, (Rect){tip.x - reach, y, 2 * reach + 1, 1}, color);
        blend(canvas, (Point){tip.x - reach - 1, y}, color, exact % DRAW_PIXEL);
        blend(canvas, (Point){tip.x + reach + 1, y}, color, exact % DRAW_PIXEL);
    }
}

void draw_pointer_right(Canvas *canvas, Point tip, int half_height, Color color)
{
    for (int column = 0; column <= half_height; column++) {
        canvas_fill_rect(canvas, (Rect){tip.x - column, tip.y - column, 1, 2 * column + 1}, color);
    }
}

void draw_pill(Canvas *canvas, Rect area, Color color)
{
    int radius = area.height / 2;
    canvas_fill_rect(canvas, (Rect){area.x + radius, area.y, area.width - 2 * radius, area.height},
                     color);
    draw_disc(canvas, (Point){area.x + radius, area.y + radius}, 2 * radius, color);
    draw_disc(canvas, (Point){area.x + area.width - radius - 1, area.y + radius}, 2 * radius,
              color);
}

uint8_t draw_alpha(uint8_t alpha)
{
    return (uint8_t)((alpha * COLOR_ALPHA_OPAQUE + DRAW_OPAQUE / 2) / DRAW_OPAQUE);
}

Color draw_fade(Color background, Color color, uint8_t alpha)
{
    return color_blend(background, color, draw_alpha(alpha));
}

void draw_veil(Canvas *canvas, Color color, uint8_t alpha)
{
    Rect area = rect_intersection(canvas->clip, canvas->bounds);
    uint8_t cover = draw_alpha(alpha);
    if (cover == 0) {
        return;
    }
    for (int y = area.y; y < area.y + area.height; y++) {
        Color *row = canvas->pixels + (y - canvas->bounds.y) * canvas->bounds.width;
        for (int x = area.x - canvas->bounds.x; x < area.x - canvas->bounds.x + area.width; x++) {
            row[x] = color_blend(row[x], color, cover);
        }
    }
}
