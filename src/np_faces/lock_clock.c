#include "lock_clock.h"

#include "core/resident.h"
#include "neodial/draw.h"

enum {
    FINE = 16,
    FULL = 256,
    CENTRE_X = 120,
    TOP = 30,
    DIGIT_WIDTH = 35,
    DIGIT_HEIGHT = 63,
    COLON_WIDTH = 7,
    GAP = 9,
    STROKE_CENTRE = 3,
    HALF_STROKE = 7 * FINE / 2,
    HALF_LENGTH = 27 * FINE / 2,
    DOT_BEVEL = 9 * FINE / 4,
    DIAGONAL = 181,
    REACH = 11,
    GLOW_REACH = REACH * FINE,
    GLOW_SHIFT = 9,
    GLOW_MOST = 104,
    CORE_FROM = FINE,
    CORE_SHIFT = 2,
    CORE_MOST = 9,
    CORE_STEP = 16,
    SOLID = 128,
    TILE_LENGTH = 25,
    TILE_WIDTH = 15,
    GHOST_ALPHA = 110,
    WINDOW_LEFT = 12,
    WINDOW_WIDTH = 216,
    DASH = 8,
    SEGMENTS = 7,
    WHITE = 0xFFFF
};

typedef struct Segment {
    uint8_t x;
    uint8_t y;
    bool upright;
} Segment;

typedef struct Shade {
    uint8_t glow;
    uint8_t solid;
} Shade;

typedef struct Tile {
    Shade shades[TILE_LENGTH][TILE_WIDTH];
} Tile;

typedef struct Levels {
    uint16_t glow[WINDOW_WIDTH];
    uint8_t solid[WINDOW_WIDTH];
    uint8_t ghost[WINDOW_WIDTH];
} Levels;

typedef struct Tint {
    uint32_t red_blue;
    uint32_t green;
} Tint;

typedef struct Paint {
    Tint bg;
    Tint ghost;
    Tint ink;
    Tint halo[GLOW_MOST / 2 + 1];
    Tint core[CORE_MOST + 1];
    bool glowing;
    bool ghosts;
} Paint;

ECHO_NP_FACES_DATA static const uint8_t DIGITS[10] = {0x77, 0x24, 0x5D, 0x6D, 0x2E,
                                                      0x6B, 0x7B, 0x25, 0x7F, 0x6F};
ECHO_NP_FACES_DATA static const Segment PLACES[SEGMENTS] = {
    {17, 3, false}, {3, 17, true},  {31, 17, true},  {17, 31, false},
    {3, 45, true},  {31, 45, true}, {17, 59, false},
};
ECHO_NP_FACES_DATA static const uint8_t DITHER[16] = {0, 8,  2, 10, 12, 4, 14, 6,
                                                      3, 11, 1, 9,  15, 7, 13, 5};

ECHO_NP_FACES_CODE static int magnitude(int value)
{
    return value < 0 ? -value : value;
}

ECHO_NP_FACES_CODE static int larger(int first, int second)
{
    return first > second ? first : second;
}

ECHO_NP_FACES_CODE static int smaller(int first, int second)
{
    return first < second ? first : second;
}

ECHO_NP_FACES_CODE static Shade shade_at(int along, int across, int half_length, int bevel)
{
    int sloped = (along + across - half_length - bevel) * DIAGONAL / FULL;
    int away = larger(larger(across - HALF_STROKE, along - half_length), sloped);
    int past = larger(along - half_length + HALF_STROKE, 0);
    int halo = larger(past, across) + smaller(past, across) * 3 / 8 - HALF_STROKE;
    int near = larger(GLOW_REACH - larger(halo, 0), 0);
    int cover = smaller(larger(FINE / 2 - away, 0), FINE) * SOLID / FINE;
    int core = smaller(larger(-away - CORE_FROM, 0) >> CORE_SHIFT, CORE_MOST);
    return (Shade){(uint8_t)(near * near >> GLOW_SHIFT), (uint8_t)(cover + core)};
}

ECHO_NP_FACES_CODE static void tile_build(Tile *tile)
{
    for (int along = 0; along < TILE_LENGTH; along++) {
        for (int across = 0; across < TILE_WIDTH; across++) {
            tile->shades[along][across] = shade_at(along * FINE, across * FINE, HALF_LENGTH, 0);
        }
    }
}

ECHO_NP_FACES_CODE static void add_shade(Levels *levels, int column, Shade shade)
{
    levels->glow[column] = (uint16_t)(levels->glow[column] + shade.glow);
    if (shade.solid > levels->solid[column]) {
        levels->solid[column] = shade.solid;
    }
}

ECHO_NP_FACES_CODE static void add_segment(Levels *levels, const Tile *tile, int centre, int down,
                                           bool upright)
{
    if (down >= (upright ? TILE_LENGTH : TILE_WIDTH)) {
        return;
    }
    const Shade *shade = upright ? tile->shades[down] : &tile->shades[0][down];
    int step = upright ? 1 : TILE_WIDTH;
    int length = upright ? TILE_WIDTH : TILE_LENGTH;
    add_shade(levels, centre, *shade);
    for (int across = 1; across < length; across++) {
        shade += step;
        add_shade(levels, centre - across, *shade);
        add_shade(levels, centre + across, *shade);
    }
}

ECHO_NP_FACES_CODE static void add_ghost(Levels *levels, const Tile *tile, int centre, int down,
                                         bool upright)
{
    int length = upright ? STROKE_CENTRE + 1 : HALF_LENGTH / FINE + 1;
    if (down > (upright ? HALF_LENGTH / FINE : STROKE_CENTRE)) {
        return;
    }
    for (int across = 0; across < length; across++) {
        uint8_t solid =
            upright ? tile->shades[down][across].solid : tile->shades[across][down].solid;
        uint8_t shown = (uint8_t)smaller(solid, SOLID);
        levels->ghost[centre - across] = shown;
        levels->ghost[centre + across] = shown;
    }
}

ECHO_NP_FACES_CODE static void add_dot(Levels *levels, int centre, int down)
{
    if (down >= TILE_WIDTH) {
        return;
    }
    for (int across = 1 - TILE_WIDTH; across < TILE_WIDTH; across++) {
        add_shade(levels, centre + across,
                  shade_at(magnitude(across) * FINE, down * FINE, HALF_STROKE, DOT_BEVEL));
    }
}

ECHO_NP_FACES_CODE static void add_character(Levels *levels, const Tile *tile, Point place,
                                             char character, bool ghosts)
{
    if (character == ':') {
        add_dot(levels, place.x + STROKE_CENTRE, magnitude(place.y - DIGIT_HEIGHT / 3));
        add_dot(levels, place.x + STROKE_CENTRE, magnitude(place.y - 2 * DIGIT_HEIGHT / 3));
        return;
    }
    unsigned strokes = character >= '0' && character <= '9' ? DIGITS[character - '0'] : DASH;
    for (int index = 0; index < SEGMENTS; index++) {
        Segment segment = PLACES[index];
        int down = magnitude(place.y - segment.y);
        if ((strokes >> index & 1U) != 0) {
            add_segment(levels, tile, place.x + segment.x, down, segment.upright);
        } else if (ghosts) {
            add_ghost(levels, tile, place.x + segment.x, down, segment.upright);
        }
    }
}

ECHO_NP_FACES_CODE static Tint tint_of(Color color)
{
    return (Tint){(uint32_t)(color >> 11) << 20 | (uint32_t)(color & 0x1F) << 4,
                  (uint32_t)(color >> 5 & 0x3F) << 4};
}

ECHO_NP_FACES_CODE static uint32_t mix_part(uint32_t from, uint32_t to, uint32_t amount)
{
    return (from * (SOLID - amount) + to * amount) / SOLID;
}

ECHO_NP_FACES_CODE static Tint mix(Tint from, Tint to, int amount)
{
    return (Tint){mix_part(from.red_blue, to.red_blue, (uint32_t)amount) & 0x01FF01FF,
                  mix_part(from.green, to.green, (uint32_t)amount)};
}

ECHO_NP_FACES_CODE static Tint tint_at(const Paint *paint, int glow, int solid, int ghost)
{
    if (solid >= SOLID) {
        return paint->core[solid - SOLID];
    }
    int halo = smaller(glow, GLOW_MOST) / 2;
    Tint tint = paint->halo[halo];
    if (ghost != 0) {
        tint = mix(mix(paint->bg, paint->ghost, ghost), paint->ink, paint->glowing ? halo : 0);
    }
    return solid == 0 ? tint : mix(tint, paint->ink, solid);
}

ECHO_NP_FACES_CODE static Color dithered(Tint tint, uint32_t dither)
{
    uint32_t red_blue = tint.red_blue + (dither << 16 | dither);
    return (Color)((red_blue >> 20) << 11 | (tint.green + dither) >> 4 << 5 |
                   (red_blue >> 4 & 0x1F));
}

ECHO_NP_FACES_CODE static void paint_mix(Paint *paint, const Palette *palette)
{
    paint->glowing = color_luminance(palette->ink) > color_luminance(palette->bg);
    paint->ghosts = palette->meter != 0;
    paint->bg = tint_of(palette->bg);
    paint->ghost = tint_of(draw_fade(palette->bg, palette->faint, GHOST_ALPHA));
    paint->ink = tint_of(palette->ink);
    for (int glow = 0; glow <= GLOW_MOST / 2; glow++) {
        paint->halo[glow] = mix(paint->bg, paint->ink, paint->glowing ? glow : 0);
    }
    for (int core = 0; core <= CORE_MOST; core++) {
        paint->core[core] =
            mix(paint->ink, tint_of(WHITE), paint->glowing ? core * CORE_STEP / 2 : 0);
    }
}

ECHO_NP_FACES_CODE static void paint_row(Canvas *canvas, int y, const Levels *levels,
                                         const Paint *paint)
{
    int first = larger(canvas->clip.x, WINDOW_LEFT);
    int last = smaller(canvas->clip.x + canvas->clip.width, WINDOW_LEFT + WINDOW_WIDTH);
    Color *row = canvas->pixels + (y - canvas->bounds.y) * canvas->bounds.width - canvas->bounds.x;
    for (int x = first; x < last; x++) {
        int column = x - WINDOW_LEFT;
        int glow = levels->glow[column];
        int solid = levels->solid[column];
        int ghost = levels->ghost[column];
        if ((glow | solid | ghost) != 0) {
            row[x] = dithered(tint_at(paint, glow, solid, ghost), DITHER[(y & 3) * 4 + (x & 3)]);
        }
    }
}

ECHO_NP_FACES_CODE static int character_width(char character)
{
    return character == ':' ? COLON_WIDTH : DIGIT_WIDTH;
}

ECHO_NP_FACES_CODE void lock_clock_draw(Canvas *canvas, const char *clock, const Palette *palette)
{
    int width = -GAP;
    int count = 0;
    while (clock[count] != '\0' && clock[count] != ' ') {
        width += character_width(clock[count++]) + GAP;
    }
    int from = larger(canvas->clip.y, TOP - REACH);
    int until = smaller(canvas->clip.y + canvas->clip.height, TOP + DIGIT_HEIGHT + REACH);
    if (from >= until || width > WINDOW_WIDTH - 2 * REACH) {
        return;
    }
    Paint paint;
    paint_mix(&paint, palette);
    Tile tile;
    tile_build(&tile);
    for (int y = from; y < until; y++) {
        Levels levels = {0};
        int x = CENTRE_X - width / 2 - WINDOW_LEFT;
        for (int index = 0; index < count; index++) {
            add_character(&levels, &tile, (Point){x, y - TOP}, clock[index], paint.ghosts);
            x += character_width(clock[index]) + GAP;
        }
        paint_row(canvas, y, &levels, &paint);
    }
}
