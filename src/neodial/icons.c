#include "neodial/icons.h"

#include <stddef.h>
#include <stdint.h>

enum {
    PARTS_MOST = 3,
    UNITS = 100
};

typedef enum Copy {
    COPY_NONE,
    COPY_MIRRORED,
    COPY_FLIPPED,
    COPY_TURNED
} Copy;

typedef struct Stroke {
    int8_t from_x;
    int8_t from_y;
    int8_t to_x;
    int8_t to_y;
    uint8_t width;
    uint8_t copy;
} Stroke;

typedef struct Part {
    const Stroke *strokes;
    int count;
} Part;

static const Stroke PLAY[] = {
    {-26, -34, 34, 0, 20, COPY_FLIPPED}, {-26, -34, -26, 34, 20, COPY_NONE},
    {-16, -17, 14, 0, 26, COPY_FLIPPED}, {-16, -17, -16, 17, 26, COPY_NONE},
};
static const Stroke PAUSE[] = {{17, -28, 17, 28, 20, COPY_MIRRORED}};
static const Stroke POSITION[] = {{-46, 0, 46, 0, 10, COPY_NONE}, {-10, 0, -10, 0, 38, COPY_NONE}};
static const Stroke QUEUE[] = {
    {-42, 28, -42, 28, 14, COPY_FLIPPED}, {-20, 28, 42, 28, 11, COPY_FLIPPED},
    {-42, 0, -42, 0, 14, COPY_NONE},      {-20, 0, 42, 0, 11, COPY_NONE},
};
static const Stroke HEART[] = {
    {0, -18, 9, -30, 11, COPY_MIRRORED},   {9, -30, 23, -35, 11, COPY_MIRRORED},
    {23, -35, 37, -29, 11, COPY_MIRRORED}, {37, -29, 43, -14, 11, COPY_MIRRORED},
    {43, -14, 38, 1, 11, COPY_MIRRORED},   {38, 1, 25, 17, 11, COPY_MIRRORED},
    {25, 17, 0, 40, 11, COPY_MIRRORED},
};
static const Stroke HEART_INSIDE[] = {
    {22, -14, 0, 8, 38, COPY_MIRRORED},
    {0, 0, 0, 22, 24, COPY_NONE},
};
static const Stroke BARS[] = {
    {-30, 36, -30, 6, 17, COPY_NONE},
    {0, 36, 0, -36, 17, COPY_NONE},
    {30, 36, 30, -12, 17, COPY_NONE},
};
static const Stroke ORDER[] = {
    {-44, 0, 42, 0, 11, COPY_NONE},
    {22, -20, 42, 0, 11, COPY_FLIPPED},
};
static const Stroke SHUFFLE[] = {
    {-46, -23, -28, -23, 10, COPY_FLIPPED}, {-28, -23, 12, 23, 10, COPY_FLIPPED},
    {12, 23, 42, 23, 10, COPY_FLIPPED},     {29, 10, 42, 23, 10, COPY_FLIPPED},
    {29, 36, 42, 23, 10, COPY_FLIPPED},
};
static const Stroke ALBUM[] = {{-42, 0, -42, 0, 20, COPY_NONE}};
static const Stroke REPEAT[] = {
    {-44, 0, -44, -10, 10, COPY_TURNED},   {-44, -10, -31, -23, 10, COPY_TURNED},
    {-31, -23, 38, -23, 10, COPY_TURNED},  {25, -37, 39, -23, 10, COPY_TURNED},
    {25, -9, 39, -23, 10, COPY_TURNED},
};
static const Stroke ONE[] = {{0, -7, 0, 7, 12, COPY_NONE}};

#define PART(strokes)                                                                              \
    {                                                                                              \
        (strokes), sizeof(strokes) / sizeof((strokes)[0])                                          \
    }

static const Part ICONS[ICON_COUNT][PARTS_MOST] = {
    [ICON_PLAY] = {PART(PLAY)},
    [ICON_PAUSE] = {PART(PAUSE)},
    [ICON_POSITION] = {PART(POSITION)},
    [ICON_QUEUE] = {PART(QUEUE)},
    [ICON_HEART] = {PART(HEART)},
    [ICON_HEART_FULL] = {PART(HEART), PART(HEART_INSIDE)},
    [ICON_BARS] = {PART(BARS)},
    [ICON_ORDER] = {PART(ORDER)},
    [ICON_SHUFFLE] = {PART(SHUFFLE)},
    [ICON_SHUFFLE_ALBUMS] = {PART(SHUFFLE), PART(ALBUM)},
    [ICON_REPEAT] = {PART(REPEAT)},
    [ICON_REPEAT_ONE] = {PART(REPEAT), PART(ONE)},
};

typedef struct Frame {
    DrawFine centre;
    int across;
    int down;
} Frame;

static DrawFine placed(Frame frame, int x, int y)
{
    return (DrawFine){frame.centre.x + x * frame.across / UNITS,
                      frame.centre.y + y * frame.down / UNITS};
}

static void draw_copy(Canvas *canvas, const Stroke *stroke, Frame frame, int width, Color color)
{
    draw_stroke(canvas, placed(frame, stroke->from_x, stroke->from_y),
                placed(frame, stroke->to_x, stroke->to_y), width, color);
}

void icon_draw(Canvas *canvas, Icon icon, DrawFine centre, int side, Color color)
{
    for (int part = 0; part < PARTS_MOST && ICONS[icon][part].strokes != NULL; part++) {
        for (int index = 0; index < ICONS[icon][part].count; index++) {
            const Stroke *stroke = &ICONS[icon][part].strokes[index];
            int width = stroke->width * side / UNITS;
            draw_copy(canvas, stroke, (Frame){centre, side, side}, width, color);
            if (stroke->copy != COPY_NONE) {
                int across = stroke->copy == COPY_FLIPPED ? side : -side;
                int down = stroke->copy == COPY_MIRRORED ? side : -side;
                draw_copy(canvas, stroke, (Frame){centre, across, down}, width, color);
            }
        }
    }
}
