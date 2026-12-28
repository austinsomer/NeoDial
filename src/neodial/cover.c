#include "neodial/cover.h"

#include <stddef.h>

#include "neodial/draw.h"

enum {
    PLAYHEAD_WIDTH = 2,
    PLAYHEAD_REACH = 3,
    FIXED_BITS = 16,
    SMOOTH_BITS = 5,
    SMOOTH_ONE = 1 << SMOOTH_BITS,
    RECORD_PERCENT = 43,
    LABEL_PERCENT = 16,
    HOLE_PERCENT = 2,
    GROOVE_FIRST = 22,
    GROOVE_STEP = 5,
    GROOVE_LAST = 38,
    GROOVES_FROM_SIDE = 40,
    RECORD_SHADE = 200,
    GROOVE_SHADE = 160,
    LABEL_TINT = 72,
    HALVINGS_MOST = 2,
    FADE_ONE = 256,
    STATUS_CLEAR = 62,
    STATUS_SOLID = 6
};

#define SPREAD_MASK 0x07E0F81Fu
#define SPREAD_HALF 0x02008010u
#define SPREAD_ONES 0x00200801u

typedef struct Shrunk {
    BlockImage image;
    int size;
    int halvings;
} Shrunk;

static const Color PLACEHOLDER_COLORS[] = {
    COLOR_RGB(0xB9, 0x47, 0x2F), COLOR_RGB(0x2F, 0x4A, 0x5C), COLOR_RGB(0xD9, 0xB4, 0x4A),
    COLOR_RGB(0x5E, 0x6B, 0x3A), COLOR_RGB(0x7A, 0x4E, 0x8C), COLOR_RGB(0xA6, 0x7C, 0x52),
    COLOR_RGB(0x4F, 0x7C, 0x8A), COLOR_RGB(0x8C, 0x6A, 0x5D), COLOR_RGB(0x6A, 0x9A, 0x6F),
    COLOR_RGB(0x3D, 0x5A, 0x6C), COLOR_RGB(0x8E, 0x3B, 0x5B), COLOR_RGB(0xC4, 0x6A, 0x2B),
    COLOR_RGB(0x3E, 0x3A, 0x6E), COLOR_RGB(0x6E, 0x8A, 0x86), COLOR_RGB(0xA3, 0x3B, 0x32),
    COLOR_RGB(0x5A, 0x46, 0x36),
};

Color cover_placeholder_color(uint32_t seed)
{
    seed ^= seed >> 13;
    seed *= 0x5BD1E995u;
    seed ^= seed >> 15;
    return PLACEHOLDER_COLORS[seed % (sizeof PLACEHOLDER_COLORS / sizeof PLACEHOLDER_COLORS[0])];
}

static Color *pixel_at(const Canvas *canvas, int x, int y)
{
    return canvas->pixels + (size_t)(y - canvas->bounds.y) * (size_t)canvas->bounds.width +
           (x - canvas->bounds.x);
}

static void draw_record(Canvas *canvas, Color color, Point centre, int side)
{
    Color dark = draw_fade(color, 0x0000, RECORD_SHADE);
    DrawPolar edge = {centre.x, centre.y, side * RECORD_PERCENT / 100};
    draw_round(canvas, edge, dark);
    if (side >= GROOVES_FROM_SIDE) {
        Color groove = draw_fade(color, 0x0000, GROOVE_SHADE);
        for (int percent = GROOVE_FIRST; percent <= GROOVE_LAST; percent += GROOVE_STEP) {
            edge.radius = side * percent / 100;
            draw_ring(canvas, edge, DRAW_PIXEL / 2, groove);
        }
    }
    edge.radius = side * LABEL_PERCENT / 100;
    draw_round(canvas, edge, draw_fade(color, 0xFFFF, LABEL_TINT));
    edge.radius = side * HOLE_PERCENT / 100;
    draw_round(canvas, edge, dark);
}

static uint32_t spread(Color color)
{
    return ((uint32_t)color | (uint32_t)color << 16) & SPREAD_MASK;
}

static Color gathered(uint32_t both)
{
    both &= SPREAD_MASK;
    return (Color)(both | both >> 16);
}

static uint32_t mix(uint32_t from, uint32_t to, uint32_t weight)
{
    return (from * (SMOOTH_ONE - weight) + to * weight + SPREAD_HALF) >> SMOOTH_BITS & SPREAD_MASK;
}

static void load_row(const Shrunk *shrunk, int y, Color *row)
{
    int block = 1 << shrunk->halvings;
    if (block == 1) {
        block_image_row(shrunk->image, y, 0, shrunk->size, row);
        return;
    }
    Color wide[BLOCK_IMAGE_MOST];
    uint32_t sums[BLOCK_IMAGE_MOST / 2] = {0};
    for (int line = 0; line < block; line++) {
        block_image_row(shrunk->image, y * block + line, 0, shrunk->size * block, wide);
        for (int x = 0; x < shrunk->size * block; x++) {
            sums[x >> shrunk->halvings] += spread(wide[x]);
        }
    }
    for (int x = 0; x < shrunk->size; x++) {
        row[x] = gathered(sums[x] >> (2 * shrunk->halvings));
    }
}

static Shrunk shrink_towards(BlockImage image, int side)
{
    Shrunk shrunk = {image, image.size, 0};
    while (shrunk.halvings < HALVINGS_MOST && shrunk.size / 2 >= side) {
        shrunk.size /= 2;
        shrunk.halvings++;
    }
    return shrunk;
}

static void draw_smooth(Canvas *canvas, const Shrunk *shrunk, Rect area, Rect visible)
{
    Color rows[2][BLOCK_IMAGE_MOST];
    int held[2] = {-1, -1};
    int last = shrunk->size - 1;
    uint32_t step = ((uint32_t)last << FIXED_BITS) / (uint32_t)(area.width - 1);
    for (int y = visible.y; y < visible.y + visible.height; y++) {
        uint32_t fy = (uint32_t)(y - area.y) * step;
        int lines[2] = {(int)(fy >> FIXED_BITS), 0};
        lines[1] = lines[0] < last ? lines[0] + 1 : last;
        for (int side = 0; side < 2; side++) {
            if (held[lines[side] & 1] != lines[side]) {
                held[lines[side] & 1] = lines[side];
                load_row(shrunk, lines[side], rows[lines[side] & 1]);
            }
        }
        const Color *upper = rows[lines[0] & 1];
        const Color *lower = rows[lines[1] & 1];
        uint32_t down = fy >> (FIXED_BITS - SMOOTH_BITS) & (SMOOTH_ONE - 1);
        Color *target = pixel_at(canvas, visible.x, y);
        uint32_t fx = (uint32_t)(visible.x - area.x) * step;
        for (int x = 0; x < visible.width; x++, fx += step) {
            int left = (int)(fx >> FIXED_BITS);
            int right = left < last ? left + 1 : last;
            uint32_t along = fx >> (FIXED_BITS - SMOOTH_BITS) & (SMOOTH_ONE - 1);
            target[x] = gathered(mix(mix(spread(upper[left]), spread(upper[right]), along),
                                     mix(spread(lower[left]), spread(lower[right]), along), down));
        }
    }
}

void cover_draw(Canvas *canvas, CoverArt art, Point centre, int side)
{
    Rect area = {centre.x - side / 2, centre.y - side / 2, side, side};
    if (!art.present || side <= 1) {
        canvas_fill_rect(canvas, area, art.placeholder);
        draw_record(canvas, art.placeholder, centre, side);
        return;
    }
    Rect visible = rect_intersection(canvas->clip, area);
    if (rect_is_empty(visible)) {
        return;
    }
    if (side == art.image.size) {
        for (int y = visible.y; y < visible.y + visible.height; y++) {
            block_image_row(art.image, y - area.y, visible.x - area.x, visible.width,
                            pixel_at(canvas, visible.x, y));
        }
        return;
    }
    Shrunk shrunk = shrink_towards(art.image, side);
    if (side == shrunk.size && visible.width == side) {
        for (int y = visible.y; y < visible.y + visible.height; y++) {
            load_row(&shrunk, y - area.y, pixel_at(canvas, visible.x, y));
        }
        return;
    }
    draw_smooth(canvas, &shrunk, area, visible);
}

void cover_fade(Canvas *canvas, CoverFade fade)
{
    static const uint8_t DITHER[4][4] = {
        {0, 16, 4, 20}, {24, 8, 28, 12}, {6, 22, 2, 18}, {30, 14, 26, 10}};
    int span = fade.solid_y - fade.clear_y;
    int length = span < 0 ? -span : span;
    int top = span < 0 ? fade.solid_y : fade.clear_y;
    Rect visible = rect_intersection(canvas->clip, (Rect){0, top, canvas->bounds.width, length});
    uint32_t color = spread(fade.color);
    for (int y = visible.y; y < visible.y + visible.height; y++) {
        uint32_t gone = (uint32_t)((y - fade.clear_y) * FADE_ONE / span);
        uint32_t weight = gone * (3 * FADE_ONE + gone) / (4 * FADE_ONE) * (uint32_t)fade.strength /
                          (FADE_ONE * DRAW_OPAQUE / SMOOTH_ONE);
        Color *row = pixel_at(canvas, visible.x, y);
        for (int x = 0; x < visible.width; x++) {
            uint32_t round = DITHER[y & 3][x & 3] * SPREAD_ONES;
            row[x] = gathered((spread(row[x]) * (SMOOTH_ONE - weight) + color * weight + round) >>
                              SMOOTH_BITS);
        }
    }
}

void cover_dim(Canvas *canvas, Color color, int strength)
{
    int most = strength < DRAW_OPAQUE ? strength : DRAW_OPAQUE;
    uint32_t weight = (uint32_t)most * SMOOTH_ONE / DRAW_OPAQUE;
    if (weight == 0) {
        return;
    }
    Rect visible = rect_intersection(canvas->clip, canvas->bounds);
    if (weight == SMOOTH_ONE) {
        canvas_fill_rect(canvas, visible, color);
        return;
    }
    uint32_t added = spread(color) * weight + SPREAD_HALF;
    for (int y = visible.y; y < visible.y + visible.height; y++) {
        Color *row = pixel_at(canvas, visible.x, y);
        for (int x = 0; x < visible.width; x++) {
            row[x] = gathered((spread(row[x]) * (SMOOTH_ONE - weight) + added) >> SMOOTH_BITS);
        }
    }
}

void cover_fade_status(Canvas *canvas, Color color, int strength)
{
    cover_fade(canvas, (CoverFade){STATUS_CLEAR, STATUS_SOLID, strength, color});
    Canvas edge = canvas_clipped(canvas, (Rect){0, 0, canvas->bounds.width, STATUS_SOLID});
    cover_dim(&edge, color, strength);
}

void cover_progress_draw(Canvas *canvas, Rect area, uint32_t position, uint32_t length,
                         ProgressStyle style)
{
    int played = 0;
    if (length > 0) {
        uint32_t reached = position < length ? position : length;
        played = (int)((uint64_t)reached * (uint32_t)area.width / length);
    }
    canvas_fill_rect(canvas, (Rect){area.x, area.y, played, area.height}, style.played);
    canvas_fill_rect(canvas, (Rect){area.x + played, area.y, area.width - played, area.height},
                     style.unplayed);
    int head = area.x + played - PLAYHEAD_WIDTH / 2;
    head = head < area.x ? area.x : head;
    head =
        head > area.x + area.width - PLAYHEAD_WIDTH ? area.x + area.width - PLAYHEAD_WIDTH : head;
    Rect mark = {head, area.y - PLAYHEAD_REACH, PLAYHEAD_WIDTH, area.height + 2 * PLAYHEAD_REACH};
    canvas_fill_rect(canvas, mark, style.playhead);
}
