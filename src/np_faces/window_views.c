#include "window_views.h"

#include "core/resident.h"
#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/motion.h"

enum {
    METER_LEFT = 13,
    PITCH = 9,
    SEGMENT = 7,
    UNLIT_ALPHA = 110,
    CENTRE_X = 120,
    CLOCK_Y = 36,
    DIGIT_WIDTH = 30,
    DIGIT_HEIGHT = 54,
    STROKE = 6,
    COLON_WIDTH = 6,
    CHARACTER_GAP = 8,
    COVER_Y = 174,
    COVER_SIDE = 140,
    METER_TOP = 104,
    LOCK_ROWS = 15,
    TITLE_Y = 266,
    DETAIL_Y = 283,
    HINT_Y = 308,
    TEXT_WIDTH = 222,
    DASH = 8,
    SIDE_BLOCKS = 10,
    BLOCKS_Y = 302,
    LINE_LEFT = 13,
    LINE_RIGHT = 227,
    LINE_LENGTH = 88,
    LINE_Y = 305,
    LOCK_LEFT = 113,
    LOCK_WIDTH = 14,
    LOCK_BODY_Y = 302,
    LOCK_BODY_HEIGHT = 10,
    SHACKLE_HEIGHT = 7,
    SHACKLE_LIFT = 4
};

ECHO_NP_FACES_DATA static const uint8_t DIGITS[10] = {0x77, 0x24, 0x5D, 0x6D, 0x2E,
                                                      0x6B, 0x7B, 0x25, 0x7F, 0x6F};
ECHO_NP_FACES_DATA static const Rect STROKES[7] = {
    {STROKE, 0, DIGIT_WIDTH - 2 * STROKE, STROKE},
    {0, STROKE, STROKE, DIGIT_HEIGHT / 2 - STROKE},
    {DIGIT_WIDTH - STROKE, STROKE, STROKE, DIGIT_HEIGHT / 2 - STROKE},
    {STROKE, (DIGIT_HEIGHT - STROKE) / 2, DIGIT_WIDTH - 2 * STROKE, STROKE},
    {0, DIGIT_HEIGHT / 2, STROKE, DIGIT_HEIGHT / 2 - STROKE},
    {DIGIT_WIDTH - STROKE, DIGIT_HEIGHT / 2, STROKE, DIGIT_HEIGHT / 2 - STROKE},
    {STROKE, DIGIT_HEIGHT - STROKE, DIGIT_WIDTH - 2 * STROKE, STROKE},
};
ECHO_NP_FACES_DATA static const char LOCKED[] = "LOCKED";
ECHO_NP_FACES_DATA static const char HINT[] = "TURN THE WHEEL TO UNLOCK";

ECHO_NP_FACES_CODE static Color unlit_color(const Palette *palette)
{
    return draw_fade(palette->bg, palette->faint, UNLIT_ALPHA);
}

ECHO_NP_FACES_CODE void window_draw_meter(Canvas *canvas, const Meter *meter,
                                          const Palette *palette, MeterPlace place)
{
    Color unlit = unlit_color(palette);
    bool themed = palette->meter != 0;
    Color lit_color = themed ? palette->meter : palette->acc;
    Color peak_color = themed ? palette->acc : palette->ink;
    int row_level = METER_ROWS * METER_ROW_ONE / place.rows;
    for (int row = 0; row < place.rows; row++) {
        int y = place.top + (place.rows - 1 - row) * PITCH;
        if (y >= canvas->clip.y + canvas->clip.height || y + SEGMENT <= canvas->clip.y) {
            continue;
        }
        for (int index = 0; index < METER_BANDS; index++) {
            int lit = meter->level[index] / row_level;
            int peak = meter->peak[index] / row_level - 1;
            Color color = row < lit ? lit_color : unlit;
            color = row == peak ? peak_color : color;
            canvas_fill_rect(canvas, (Rect){METER_LEFT + index * PITCH, y, SEGMENT, SEGMENT},
                             color);
        }
    }
}

ECHO_NP_FACES_CODE static int character_width(char character)
{
    return character == ':' ? COLON_WIDTH : DIGIT_WIDTH;
}

ECHO_NP_FACES_CODE static void draw_character(Canvas *canvas, int x, char character,
                                              const Palette *palette)
{
    if (character == ':') {
        canvas_fill_rect(canvas, (Rect){x, CLOCK_Y + 14, STROKE, STROKE}, palette->ink);
        canvas_fill_rect(canvas, (Rect){x, CLOCK_Y + 34, STROKE, STROKE}, palette->ink);
        return;
    }
    unsigned strokes = character >= '0' && character <= '9' ? DIGITS[character - '0'] : DASH;
    for (int index = 0; index < 7; index++) {
        bool lit = (strokes >> index & 1u) != 0;
        if (lit || palette->meter != 0) {
            Rect stroke = STROKES[index];
            stroke.x += x;
            stroke.y += CLOCK_Y;
            canvas_fill_rect(canvas, stroke, lit ? palette->ink : unlit_color(palette));
        }
    }
}

ECHO_NP_FACES_CODE static void draw_clock(Canvas *canvas, const char *clock, const Palette *palette)
{
    int width = -CHARACTER_GAP;
    int count = 0;
    while (clock[count] != '\0' && clock[count] != ' ') {
        width += character_width(clock[count++]) + CHARACTER_GAP;
    }
    int x = CENTRE_X - width / 2;
    for (int index = 0; index < count; index++) {
        draw_character(canvas, x, clock[index], palette);
        x += character_width(clock[index]) + CHARACTER_GAP;
    }
}

ECHO_NP_FACES_CODE static void draw_padlock(Canvas *canvas, int32_t progress,
                                            const Palette *palette)
{
    Color color = progress >= MOTION_ONE ? palette->acc : palette->ink;
    int lift = (int)(progress * SHACKLE_LIFT / MOTION_ONE);
    int top = LOCK_BODY_Y - SHACKLE_HEIGHT - lift;
    canvas_fill_rect(canvas, (Rect){LOCK_LEFT + 3, top, LOCK_WIDTH - 6, 2}, color);
    canvas_fill_rect(canvas, (Rect){LOCK_LEFT + 2, top + 1, 2, SHACKLE_HEIGHT + lift - 1}, color);
    canvas_fill_rect(canvas, (Rect){LOCK_LEFT + LOCK_WIDTH - 4, top + 1, 2, SHACKLE_HEIGHT - 1},
                     color);
    canvas_fill_rect(canvas, (Rect){LOCK_LEFT, LOCK_BODY_Y, LOCK_WIDTH, LOCK_BODY_HEIGHT}, color);
    canvas_fill_rect(canvas, (Rect){CENTRE_X - 1, LOCK_BODY_Y + 3, 2, 4}, palette->bg);
}

ECHO_NP_FACES_CODE static void draw_unlock_blocks(Canvas *canvas, int32_t progress,
                                                  const Palette *palette)
{
    int lit = (int)((progress * SIDE_BLOCKS + MOTION_ONE - 1) / MOTION_ONE);
    for (int index = 0; index < SIDE_BLOCKS; index++) {
        Color color = index < lit ? palette->meter : unlit_color(palette);
        color = index == lit - 1 ? palette->acc : color;
        int offset = index * PITCH;
        canvas_fill_rect(canvas, (Rect){METER_LEFT + offset, BLOCKS_Y, SEGMENT, SEGMENT}, color);
        canvas_fill_rect(
            canvas,
            (Rect){METER_LEFT + (METER_BANDS - 1) * PITCH - offset, BLOCKS_Y, SEGMENT, SEGMENT},
            color);
    }
}

ECHO_NP_FACES_CODE static void draw_unlock_lines(Canvas *canvas, int32_t progress,
                                                 const Palette *palette)
{
    int length = (int)(progress * LINE_LENGTH / MOTION_ONE);
    canvas_fill_rect(canvas, (Rect){LINE_LEFT, LINE_Y, LINE_LENGTH, 2}, palette->faint);
    canvas_fill_rect(canvas, (Rect){LINE_RIGHT - LINE_LENGTH, LINE_Y, LINE_LENGTH, 2},
                     palette->faint);
    canvas_fill_rect(canvas, (Rect){LINE_LEFT, LINE_Y, length, 2}, palette->ink);
    canvas_fill_rect(canvas, (Rect){LINE_RIGHT - length, LINE_Y, length, 2}, palette->ink);
    canvas_fill_rect(canvas, (Rect){LINE_LEFT + length - 1, LINE_Y - 3, 2, 8}, palette->acc);
    canvas_fill_rect(canvas, (Rect){LINE_RIGHT - length - 1, LINE_Y - 3, 2, 8}, palette->acc);
}

ECHO_NP_FACES_CODE static void draw_unlock(Canvas *canvas, int32_t progress, const Palette *palette)
{
    if (palette->meter != 0) {
        draw_unlock_blocks(canvas, progress, palette);
    } else {
        draw_unlock_lines(canvas, progress, palette);
    }
    draw_padlock(canvas, progress, palette);
}

ECHO_NP_FACES_CODE void window_draw_lock(Canvas *canvas, const LockLook *look)
{
    const Palette *palette = look->palette;
    canvas_clear(canvas, palette->bg);
    chrome_status(canvas, palette, LOCKED, look->battery_percent);
    draw_clock(canvas, look->clock, palette);
    if (look->spectrum) {
        window_draw_meter(canvas, look->meter, palette, (MeterPlace){METER_TOP, LOCK_ROWS});
    } else {
        cover_draw_smooth(canvas, look->art, (Point){CENTRE_X, COVER_Y}, COVER_SIDE);
    }
    DrawText text = {.font = &FONT_NEODIAL_MEDIUM_15,
                     .color = palette->ink,
                     .align = DRAW_CENTER,
                     .max_width = TEXT_WIDTH};
    draw_text(canvas, text, (Point){CENTRE_X, TITLE_Y}, look->title);
    text.font = &FONT_NEODIAL_REGULAR_12;
    text.color = palette->mute;
    draw_text(canvas, text, (Point){CENTRE_X, DETAIL_Y}, look->detail);
    if (look->unlock > 0) {
        draw_unlock(canvas, look->unlock, palette);
        return;
    }
    text.font = &FONT_NEODIAL_REGULAR_11;
    draw_text(canvas, text, (Point){CENTRE_X, HINT_Y}, HINT);
}
