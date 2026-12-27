#include "neodial/home_dial.h"

#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/home_view.h"
#include "neodial/motion.h"

enum {
    LABEL_REACH = 1300,
    DIAL_X = 120,
    DIAL_Y = 430,
    DIAL_RADIUS = 206,
    LABEL_RADIUS = 176,
    LIT_UNTIL = 350,
    DARK_FROM = 750,
    NAME_SMALL = 136,
    NAME_DROP = 8 * DRAW_PIXEL,
    NAME_SINK = 2 * DRAW_PIXEL,
    DEGREES_PER_SOURCE = 3000,
    TICKS_PER_SOURCE = 4,
    VISIBLE_DEGREES = 5000,
    DOTS_Y = 306,
    DOT_ON = 2 * DRAW_PIXEL + DRAW_PIXEL / 2,
    DOT_OFF = 2 * DRAW_PIXEL
};

static int offset_of(const Home *home, int index_thousandths)
{
    int32_t away = home_distance(home, home->position, index_thousandths);
    return (int)((int64_t)away * DEGREES_PER_SOURCE / MOTION_ONE);
}

static void draw_ticks(Canvas *canvas, const Home *home, const Palette *palette)
{
    DrawPolar outer = {DIAL_X, DIAL_Y, DIAL_RADIUS};
    int ticks = TICKS_PER_SOURCE * home->sources.count;
    for (int tick = 0; tick < ticks; tick++) {
        int angle = offset_of(home, tick * MOTION_ONE / TICKS_PER_SOURCE);
        if (angle > VISIBLE_DEGREES || angle < -VISIBLE_DEGREES) {
            continue;
        }
        bool major = tick % TICKS_PER_SOURCE == 0;
        draw_tick(canvas, outer, (DrawTick){angle, major ? 10 : 5, DRAW_FINE},
                  major ? palette->ink : palette->mute);
    }
}

static int between(int value, int low, int high)
{
    int past = value < low ? 0 : (value > high ? high - low : value - low);
    return past * MOTION_ONE / (high - low);
}

static Color name_color(const Palette *palette, int distance)
{
    if (distance > MOTION_ONE) {
        int left = MOTION_ONE - between(distance, MOTION_ONE, LABEL_REACH);
        return draw_fade(palette->bg, palette->mute, (uint8_t)(left * DRAW_OPAQUE / MOTION_ONE));
    }
    int lit = MOTION_ONE - between(distance, LIT_UNTIL, DARK_FROM);
    return draw_fade(palette->mute, palette->ink, (uint8_t)(lit * DRAW_OPAQUE / MOTION_ONE));
}

static void draw_source_names(Canvas *canvas, const Home *home, const Palette *palette)
{
    DrawPolar ring = {DIAL_X, DIAL_Y, LABEL_RADIUS};
    for (int index = 0; index < home->sources.count; index++) {
        int away = home_distance(home, home->position, index * MOTION_ONE);
        int distance = away < 0 ? -away : away;
        if (distance > LABEL_REACH) {
            continue;
        }
        int size = MOTION_ONE - between(distance, 0, MOTION_ONE);
        DrawFine spot = draw_polar_fine(ring, offset_of(home, index * MOTION_ONE));
        spot.y += NAME_DROP + size * NAME_SINK / MOTION_ONE;
        DrawLabel name = {&FONT_NEODIAL_MEDIUM_24, name_color(palette, distance),
                          NAME_SMALL + size * (DRAW_PIXEL - NAME_SMALL) / MOTION_ONE};
        draw_label(canvas, name, spot, home_source_name(home->sources.list[index]));
    }
}

static void draw_pointer_and_dots(Canvas *canvas, const Home *home, const Palette *palette)
{
    draw_pointer_down(canvas, (Point){120, 214}, 6, palette->acc);
    draw_thick_line(canvas, (Point){119, 224}, (Point){119, 234}, palette->acc);
    int count = home->sources.count;
    int first = 120 - (count - 1) * 5;
    int32_t span = count * MOTION_ONE;
    int current = (int)(((home->position + MOTION_ONE / 2) % span + span) % span / MOTION_ONE);
    for (int index = 0; index < count; index++) {
        bool on = index == current;
        draw_dot(canvas, (Point){first + index * 10, DOTS_Y}, on ? DOT_ON : DOT_OFF,
                 on ? palette->acc : palette->faint);
    }
}

void home_dial_draw(Canvas *canvas, const Home *home, const Palette *palette)
{
    draw_ring(canvas, (DrawPolar){DIAL_X, DIAL_Y, DIAL_RADIUS}, DRAW_FINE, palette->ink);
    draw_ticks(canvas, home, palette);
    draw_source_names(canvas, home, palette);
    draw_pointer_and_dots(canvas, home, palette);
}
