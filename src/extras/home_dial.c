#include "neodial/home_dial.h"

#include <stddef.h>

#include "core/utf8.h"
#include "gfx/text.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/home_view.h"
#include "neodial/motion.h"

enum {
    FULL = 128,
    WHITE = 0xFFFF,
    SCREEN = 240,
    DIAL_X = 120,
    DIAL_Y = 430,
    GLASS_RADIUS = 214,
    GLASS_SQUARE = GLASS_RADIUS * GLASS_RADIUS,
    RIM_EDGE = 300,
    RIM_GAP = 520,
    RIM_BRIGHT = 122,
    RIM_LOSS = 104,
    BODY_SHIFT = 8,
    BODY_STEPS = 132,
    BODY_PEAK = 5,
    BODY_BEND = 63,
    BODY_END = 122,
    POOL_Y = 238,
    POOL_SHIFT = 7,
    POOL_STEPS = 100,
    POOL_LIGHT = 60,
    POOL_WHITE = 110,
    TOP = 192,
    MARK_TOP = 206,
    MARK_BOTTOM = 240,
    MARK_WIDTH = 3 * DRAW_PIXEL,
    SPARK_REACH = 14,
    SPARK_LIGHT = 74,
    TICK_RADIUS = 208,
    TICKS_PER_SOURCE = 10,
    TICK_LONG = 10,
    TICK_SHORT = 6,
    TICK_THICK = 2 * DRAW_PIXEL,
    TICK_REACH = 1150,
    TICK_DIM = 45,
    DEGREES_PER_SOURCE = 3000,
    VISIBLE_DEGREES = 3600,
    NAME_RADIUS = 168,
    NAME_DROP = 10 * DRAW_PIXEL,
    NAME_SMALL = 136,
    NAME_REACH = 1450,
    NAMES_LIT = 2,
    TRIG_BITS = 15,
    HALO_CELL = 4,
    HALO_MARGIN = 3,
    HALO_COLUMNS = 38,
    HALO_ROWS = 14,
    HALO_FROM = 300,
    HALO_LIGHT = 74,
    HALO_SPACE = 16,
    HALO_ABOVE = 34,
    HALO_BELOW = 20,
    CELL_PARTS = 16,
    LETTER_SIDE = 26,
    STEP_BITS = 10,
    STEP_ONE = 1 << STEP_BITS,
    STEP_LOSS = 8 + TRIG_BITS - 3 - STEP_BITS,
    INK_BITS = 4,
    INK_PARTS = 1 << INK_BITS
};

typedef struct Tint {
    uint32_t red_blue;
    uint32_t green;
} Tint;

typedef struct Glass {
    Tint body[BODY_STEPS];
    Tint bg;
    Tint ink;
    Tint light;
    Tint spark;
    uint8_t pool[POOL_STEPS];
    bool dark;
} Glass;

typedef struct Name {
    const Font *font;
    const char *text;
    DrawFine at;
    int width;
    int sine;
    int cosine;
    int scale;
    int lit;
    int distance;
} Name;

typedef struct Step {
    int along;
    int down;
} Step;

typedef struct Shades {
    Tint pairs[DIAL_X / 2 + 1][2];
} Shades;

typedef struct Letter {
    unsigned width;
    unsigned height;
    uint8_t levels[LETTER_SIDE * LETTER_SIDE];
} Letter;

typedef struct Halo {
    const Name *name;
    int strength;
    uint8_t cells[HALO_ROWS][HALO_COLUMNS];
} Halo;

typedef struct Halos {
    Halo list[NAMES_LIT];
    int count;
} Halos;

static const uint8_t DITHER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

static int magnitude(int value)
{
    return value < 0 ? -value : value;
}

static int larger(int first, int second)
{
    return first > second ? first : second;
}

static int smaller(int first, int second)
{
    return first < second ? first : second;
}

static Tint tint_of(Color color)
{
    return (Tint){(uint32_t)(color >> 11) << 20 | (uint32_t)(color & 0x1F) << 4,
                  (uint32_t)(color >> 5 & 0x3F) << 4};
}

static Tint mix(Tint from, Tint to, int amount)
{
    uint32_t part = (uint32_t)amount;
    return (Tint){(from.red_blue * (FULL - part) + to.red_blue * part) / FULL & 0x01FF01FF,
                  (from.green * (FULL - part) + to.green * part) / FULL};
}

static Color dithered(Tint tint, uint32_t dither)
{
    uint32_t red_blue = tint.red_blue + (dither << 16 | dither);
    return (Color)((red_blue >> 20) << 11 | (tint.green + dither) >> 4 << 5 |
                   (red_blue >> 4 & 0x1F));
}

static int body_amount(int step, int peak)
{
    if (step < BODY_PEAK) {
        return peak * (BODY_END + step * BODY_END / BODY_PEAK) / (2 * BODY_END);
    }
    if (step < BODY_BEND) {
        return peak - (step - BODY_PEAK) * (peak * 5 / 8) / (BODY_BEND - BODY_PEAK);
    }
    return larger(BODY_END - step, 0) * (peak * 3 / 8) / (BODY_END - BODY_BEND);
}

static void glass_mix(Glass *glass, const Palette *palette)
{
    glass->dark = color_luminance(palette->ink) > color_luminance(palette->bg);
    glass->bg = tint_of(palette->bg);
    glass->ink = tint_of(palette->ink);
    glass->light = tint_of(glass->dark ? palette->mute : WHITE);
    glass->spark = tint_of(palette->acc);
    Tint faint = tint_of(palette->faint);
    for (int step = 0; step < BODY_STEPS; step++) {
        glass->body[step] =
            mix(glass->bg, faint, body_amount(step, glass->dark ? FULL : FULL * 3 / 4));
    }
    int peak = glass->dark ? POOL_LIGHT : POOL_WHITE;
    for (int step = 0; step < POOL_STEPS; step++) {
        int left = (POOL_STEPS - step) * (POOL_STEPS - step);
        glass->pool[step] =
            (uint8_t)(left * left / (POOL_STEPS * POOL_STEPS) * peak / (POOL_STEPS * POOL_STEPS));
    }
}

static void halo_fill(Halo *halo)
{
    const Name *name = halo->name;
    const char *cursor = name->text;
    int pen = HALO_MARGIN * HALO_CELL;
    int baseline = name->font->ascent + HALO_MARGIN * HALO_CELL;
    for (uint32_t letter = utf8_next(&cursor); letter != 0; letter = utf8_next(&cursor)) {
        const Glyph *glyph = font_find_glyph(name->font, letter);
        if (glyph == NULL) {
            continue;
        }
        const uint8_t *bitmap = font_glyph_bitmap(name->font, glyph);
        for (int y = 0; y < glyph->height; y++) {
            int row = (baseline - glyph->top + y) / HALO_CELL;
            for (int x = 0; x < glyph->width; x++) {
                int column = (pen + glyph->left + x) / HALO_CELL;
                if (row >= 0 && row < HALO_ROWS && column < HALO_COLUMNS) {
                    halo->cells[row][column] = (uint8_t)(halo->cells[row][column] +
                                                         font_bitmap_level(bitmap, glyph, x, y));
                }
            }
        }
        pen += glyph->advance;
    }
}

static void soften(uint8_t *cell, int count, int stride)
{
    int before = 0;
    for (int index = 0; index < count; index++) {
        int here = cell[index * stride];
        int after = index + 1 < count ? cell[(index + 1) * stride] : 0;
        cell[index * stride] = (uint8_t)((before + 2 * here + after + 2) / 4);
        before = here;
    }
}

static void halo_build(Halo *halo, const Name *name)
{
    *halo = (Halo){.name = name, .strength = name->lit * HALO_LIGHT / MOTION_ONE};
    halo_fill(halo);
    for (int pass = 0; pass < 2; pass++) {
        for (int row = 0; row < HALO_ROWS; row++) {
            soften(halo->cells[row], HALO_COLUMNS, 1);
        }
        for (int column = 0; column < HALO_COLUMNS; column++) {
            soften(&halo->cells[0][column], HALO_ROWS, HALO_COLUMNS);
        }
    }
}

static Step name_step(const Name *name)
{
    int inverse = DRAW_PIXEL * DRAW_PIXEL / name->scale;
    return (Step){inverse * (name->cosine >> 3) >> STEP_LOSS,
                  -inverse * (name->sine >> 3) >> STEP_LOSS};
}

static DrawFine name_place(const Name *name, Step step, int x, int y)
{
    int dx = x * DRAW_PIXEL - name->at.x;
    int dy = y * DRAW_PIXEL - name->at.y;
    return (DrawFine){dx * step.along - dy * step.down + name->width / 2 * STEP_ONE * DRAW_PIXEL,
                      dy * step.along + dx * step.down};
}

static void halo_row(const Halo *halo, int y, uint8_t *light)
{
    const Name *name = halo->name;
    int middle = name->at.x / DRAW_PIXEL;
    int first = larger(middle - name->width / 2 - HALO_SPACE, 0) & ~1;
    int last = smaller(middle + name->width / 2 + HALO_SPACE, SCREEN);
    Step step = name_step(name);
    DrawFine place = name_place(name, step, first, y);
    int cell = HALO_CELL * STEP_ONE;
    int middle_of_cell = STEP_ONE / 2 - cell / 2;
    int across = (place.x >> 8) + HALO_MARGIN * cell + middle_of_cell;
    int down =
        (place.y >> 8) + (name->font->ascent + HALO_MARGIN * HALO_CELL) * STEP_ONE + middle_of_cell;
    unsigned columns = (HALO_COLUMNS - 1) * (unsigned)cell;
    unsigned rows = (HALO_ROWS - 1) * (unsigned)cell;
    for (int x = first; x < last; x += 2, across += 2 * step.along, down += 2 * step.down) {
        if ((unsigned)across >= columns || (unsigned)down >= rows) {
            continue;
        }
        const uint8_t *upper = &halo->cells[down / cell][across / cell];
        const uint8_t *lower = upper + HALO_COLUMNS;
        int right = across % cell / (cell / CELL_PARTS);
        int below = down % cell / (cell / CELL_PARTS);
        int level = (upper[0] * (CELL_PARTS - right) + upper[1] * right) * (CELL_PARTS - below) +
                    (lower[0] * (CELL_PARTS - right) + lower[1] * right) * below;
        level = level * halo->strength / (FULL * CELL_PARTS * CELL_PARTS);
        light[x] = (uint8_t)smaller(light[x] + level, FULL);
    }
}

static bool halo_reaches(const Name *name, int from, int until)
{
    int middle = name->at.y / DRAW_PIXEL;
    int lean = magnitude(name->sine) * (name->width / 2) / (1 << TRIG_BITS);
    return from <= middle + HALO_BELOW + lean && until > middle - HALO_ABOVE - lean;
}

static int spark_at(int across, int y, bool dark)
{
    int down = larger(larger(MARK_TOP - y, y - MARK_BOTTOM), 0);
    int away = larger(across, down) + smaller(across, down) * 3 / 8;
    int reach = dark ? SPARK_REACH : SPARK_REACH / 2;
    int left = larger(reach - away, 0);
    return left * left * (dark ? SPARK_LIGHT : SPARK_LIGHT / 2) / (reach * reach);
}

static int rim_at(int across, int gap)
{
    int past = gap * (DRAW_PIXEL / 2) / GLASS_RADIUS;
    int cover = smaller(RIM_EDGE - magnitude(past), DRAW_PIXEL);
    return cover > 0 ? cover * (RIM_BRIGHT - across * RIM_LOSS / DIAL_X) / DRAW_PIXEL : 0;
}

static void shade_row(Shades *shades, int y, const Glass *glass, const Halos *halos)
{
    uint8_t light[SCREEN + 2] = {0};
    for (int index = 0; index < halos->count; index++) {
        if (halo_reaches(halos->list[index].name, y, y + 1)) {
            halo_row(&halos->list[index], y, light);
        }
    }
    int down = y - DIAL_Y;
    int fall = (y - POOL_Y) * (y - POOL_Y);
    int row_gap = GLASS_SQUARE - down * down;
    for (int across = 0; across <= DIAL_X; across += 2) {
        int square = across * across;
        int ring = larger(row_gap - square, 0) >> BODY_SHIFT;
        int step = (square + fall) >> POOL_SHIFT;
        Tint body = glass->body[smaller(ring, BODY_STEPS - 1)];
        int glow = step < POOL_STEPS ? glass->pool[step] : 0;
        int left = light[DIAL_X - across];
        int right = light[DIAL_X + across];
        Tint *pair = shades->pairs[across / 2];
        pair[0] = mix(body, glass->light, smaller(glow + left, FULL));
        pair[1] = left == right ? pair[0] : mix(body, glass->light, smaller(glow + right, FULL));
    }
}

static void paint_row(Canvas *canvas, int y, const Glass *glass, const Shades *shades)
{
    int first = canvas->clip.x;
    int last = smaller(canvas->clip.x + canvas->clip.width, SCREEN);
    Color *row = canvas->pixels + (y - canvas->bounds.y) * canvas->bounds.width - canvas->bounds.x;
    const uint8_t *dither = &DITHER[(y & 3) * 4];
    int down = y - DIAL_Y;
    int gap = GLASS_SQUARE - down * down;
    int sparks = y < MARK_BOTTOM + SPARK_REACH ? SPARK_REACH : 0;
    for (int across = 0; across <= DIAL_X; gap -= 2 * across + 1, across++) {
        if (gap < -RIM_GAP && across >= sparks) {
            return;
        }
        const Tint *pair = shades->pairs[across / 2];
        Tint left = pair[0];
        Tint right = pair[1];
        if (gap < RIM_GAP || across < sparks) {
            int spark = across < sparks ? spark_at(across, y, glass->dark) : 0;
            int rim = gap < RIM_GAP ? rim_at(across, gap) : 0;
            if (gap < -RIM_GAP && spark == 0) {
                continue;
            }
            left = mix(mix(gap > 0 ? left : glass->bg, glass->ink, rim), glass->spark, spark);
            right = mix(mix(gap > 0 ? right : glass->bg, glass->ink, rim), glass->spark, spark);
        }
        int x = DIAL_X - across;
        if (x >= first && x < last) {
            row[x] = dithered(left, dither[x & 3]);
        }
        x = DIAL_X + across;
        if (x >= first && x < last) {
            row[x] = dithered(right, dither[x & 3]);
        }
    }
}

static int offset_of(const Home *home, int32_t place)
{
    int32_t away = home_distance(home, home->position, place);
    return (int)((int64_t)away * DEGREES_PER_SOURCE / MOTION_ONE);
}

static void draw_ticks(Canvas *canvas, const Home *home, const Palette *palette)
{
    DrawPolar outer = {DIAL_X, DIAL_Y, TICK_RADIUS};
    int reach = TICK_REACH * DEGREES_PER_SOURCE / MOTION_ONE;
    Color dim = draw_fade(palette->bg, palette->mute, 2 * TICK_DIM);
    for (int tick = 0; tick < TICKS_PER_SOURCE * home->sources.count; tick++) {
        int angle = offset_of(home, tick * MOTION_ONE / TICKS_PER_SOURCE);
        if (magnitude(angle) > VISIBLE_DEGREES) {
            continue;
        }
        bool major = tick % TICKS_PER_SOURCE == 0;
        int near = larger(reach - magnitude(angle), 0) * DRAW_OPAQUE / reach;
        draw_tick(canvas, outer,
                  (DrawTick){angle, major ? TICK_LONG : TICK_SHORT, major ? TICK_THICK : DRAW_FINE},
                  draw_fade(dim, palette->ink, (uint8_t)near));
    }
}

static int names_shown(Name *names, const Home *home)
{
    DrawPolar ring = {DIAL_X, DIAL_Y, NAME_RADIUS};
    const Font *font = &FONT_NEODIAL_MEDIUM_24;
    int count = 0;
    for (int index = 0; index < home->sources.count; index++) {
        int distance = magnitude(home_distance(home, home->position, index * MOTION_ONE));
        if (distance >= NAME_REACH) {
            continue;
        }
        int angle = offset_of(home, index * MOTION_ONE);
        int lean = angle * 4 / 5;
        int near = MOTION_ONE - smaller(distance, MOTION_ONE);
        int size = near * near / MOTION_ONE * (3 * MOTION_ONE - 2 * near) / MOTION_ONE;
        int lit = larger(MOTION_ONE - distance - HALO_FROM, 0);
        const char *text = home_source_name(home->sources.list[index]);
        Name name = {.font = font,
                     .text = text,
                     .at = draw_polar_fine(ring, angle),
                     .width = text_width(font, text),
                     .sine = draw_sin(lean),
                     .cosine = draw_cos(lean),
                     .scale = NAME_SMALL + size * (DRAW_PIXEL - NAME_SMALL) / MOTION_ONE,
                     .lit = lit * MOTION_ONE / (MOTION_ONE - HALO_FROM),
                     .distance = distance};
        name.at.y += NAME_DROP;
        names[count++] = name;
    }
    return count;
}

static void letter_open(Letter *letter, const Name *name, const Glyph *glyph)
{
    *letter = (Letter){.width = (unsigned)smaller(glyph->width, LETTER_SIDE - 2),
                       .height = (unsigned)smaller(glyph->height, LETTER_SIDE - 2)};
    const uint8_t *bitmap = font_glyph_bitmap(name->font, glyph);
    for (unsigned y = 0; y < letter->height; y++) {
        uint8_t *level = &letter->levels[(y + 1) * LETTER_SIDE + 1];
        for (unsigned x = 0; x < letter->width; x++) {
            level[x] = font_bitmap_level(bitmap, glyph, (int)x, (int)y);
        }
    }
}

static int ink_at(const Letter *letter, int across, int down)
{
    unsigned column = (unsigned)((across >> STEP_BITS) + 1);
    unsigned line = (unsigned)((down >> STEP_BITS) + 1);
    if (column > letter->width || line > letter->height) {
        return 0;
    }
    int right = across >> (STEP_BITS - INK_BITS) & (INK_PARTS - 1);
    int below = down >> (STEP_BITS - INK_BITS) & (INK_PARTS - 1);
    const uint8_t *upper = &letter->levels[line * LETTER_SIDE + column];
    const uint8_t *lower = upper + LETTER_SIDE;
    return (upper[0] * (INK_PARTS - right) + upper[1] * right) * (INK_PARTS - below) +
           (lower[0] * (INK_PARTS - right) + lower[1] * right) * below;
}

static void draw_glyph(Canvas *canvas, const Name *name, const Glyph *glyph, int pen, Color color)
{
    int left = pen + glyph->left - name->width / 2;
    int half_width = glyph->width / 2 + 1;
    int half_height = glyph->height / 2 + 1;
    int middle_x = (left * 2 + glyph->width) * DRAW_PIXEL / 2;
    int middle_y = (glyph->height - glyph->top * 2) * DRAW_PIXEL / 2;
    int sine = name->sine >> 7;
    int cosine = name->cosine >> 7;
    int centre_x =
        name->at.x + (middle_x * cosine - middle_y * sine) / DRAW_PIXEL * name->scale / DRAW_PIXEL;
    int centre_y =
        name->at.y + (middle_x * sine + middle_y * cosine) / DRAW_PIXEL * name->scale / DRAW_PIXEL;
    int reach_x = (half_width * cosine + half_height * magnitude(sine)) * name->scale / DRAW_PIXEL;
    int reach_y = (half_width * magnitude(sine) + half_height * cosine) * name->scale / DRAW_PIXEL;
    Rect area = {(centre_x - reach_x) / DRAW_PIXEL - 1, (centre_y - reach_y) / DRAW_PIXEL - 1,
                 reach_x * 2 / DRAW_PIXEL + 3, reach_y * 2 / DRAW_PIXEL + 3};
    Rect visible = rect_intersection(area, canvas->clip);
    if (rect_is_empty(visible)) {
        return;
    }
    Letter letter;
    letter_open(&letter, name, glyph);
    Step step = name_step(name);
    int spread = (DRAW_PIXEL * DRAW_PIXEL / name->scale - DRAW_PIXEL) * STEP_ONE / DRAW_PIXEL / 2;
    for (int y = visible.y; y < visible.y + visible.height; y++) {
        DrawFine place = name_place(name, step, visible.x, y);
        int across = (place.x >> 8) - (pen + glyph->left) * STEP_ONE;
        int down = (place.y >> 8) + glyph->top * STEP_ONE;
        for (int x = visible.x; x < visible.x + visible.width; x++) {
            int ink = 0;
            if (spread == 0) {
                ink = ink_at(&letter, across, down);
            } else {
                ink = (ink_at(&letter, across - spread, down - spread) +
                       ink_at(&letter, across + spread, down - spread) +
                       ink_at(&letter, across - spread, down + spread) +
                       ink_at(&letter, across + spread, down + spread)) /
                      4;
            }
            int level = (ink + INK_PARTS * INK_PARTS / 2) / (INK_PARTS * INK_PARTS);
            if (level > 0) {
                canvas_blend_pixel(canvas, (Point){x, y}, color, (uint8_t)level);
            }
            across += step.along;
            down += step.down;
        }
    }
}

static Color name_color(const Name *name, const Palette *palette, bool dark)
{
    int near = MOTION_ONE - name->distance * MOTION_ONE / NAME_REACH;
    int seen = smaller(DRAW_OPAQUE / 2 + near * DRAW_OPAQUE / MOTION_ONE, DRAW_OPAQUE);
    if (name->distance > MOTION_ONE) {
        seen = seen * (NAME_REACH - name->distance) / (NAME_REACH - MOTION_ONE);
    }
    Color quiet = draw_fade(palette->bg, palette->mute, (uint8_t)seen);
    Color bright = dark ? draw_fade(palette->ink, WHITE, DRAW_OPAQUE / 2) : palette->ink;
    return draw_fade(quiet, bright, (uint8_t)(name->lit * DRAW_OPAQUE / MOTION_ONE));
}

static void draw_name(Canvas *canvas, const Name *name, Color color)
{
    int pen = 0;
    const char *cursor = name->text;
    for (uint32_t letter = utf8_next(&cursor); letter != 0; letter = utf8_next(&cursor)) {
        const Glyph *glyph = font_find_glyph(name->font, letter);
        if (glyph != NULL) {
            draw_glyph(canvas, name, glyph, pen, color);
            pen += glyph->advance;
        }
    }
}

static void draw_mark(Canvas *canvas, const Palette *palette, bool dark)
{
    DrawFine top = {DIAL_X * DRAW_PIXEL, MARK_TOP * DRAW_PIXEL + DRAW_PIXEL};
    DrawFine bottom = {DIAL_X * DRAW_PIXEL, MARK_BOTTOM * DRAW_PIXEL - DRAW_PIXEL};
    draw_stroke(canvas, top, bottom, MARK_WIDTH, palette->acc);
    canvas_fill_rect(canvas, (Rect){DIAL_X, MARK_TOP + 2, 1, MARK_BOTTOM - MARK_TOP - 3},
                     draw_fade(palette->acc, WHITE, dark ? DRAW_OPAQUE / 2 : 0));
}

void home_dial_draw(Canvas *canvas, const Home *home, const Palette *palette)
{
    int from = larger(canvas->clip.y, TOP);
    int until = canvas->clip.y + canvas->clip.height;
    if (from >= until) {
        return;
    }
    Name names[HOME_SOURCE_COUNT];
    int count = names_shown(names, home);
    Glass glass;
    glass_mix(&glass, palette);
    Halos halos;
    halos.count = 0;
    for (int index = 0; index < count && glass.dark && halos.count < NAMES_LIT; index++) {
        if (names[index].lit > 0 && halo_reaches(&names[index], from - 1, until)) {
            halo_build(&halos.list[halos.count++], &names[index]);
        }
    }
    Shades shades;
    for (int y = from; y < until; y++) {
        if (y == from || (y & 1) == 0) {
            shade_row(&shades, y & ~1, &glass, &halos);
        }
        paint_row(canvas, y, &glass, &shades);
    }
    draw_ticks(canvas, home, palette);
    for (int index = 0; index < count; index++) {
        draw_name(canvas, &names[index], name_color(&names[index], palette, glass.dark));
    }
    draw_mark(canvas, palette, glass.dark);
}
