#include "window_views.h"

#include "core/resident.h"
#include "core/string_builder.h"
#include "lock_clock.h"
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
    COVER_Y = 174,
    COVER_SIDE = 140,
    METER_TOP = 104,
    LOCK_ROWS = 15,
    TITLE_Y = 266,
    DETAIL_Y = 283,
    TEXT_WIDTH = 222,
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
    SHACKLE_LIFT = 4,
    CELL_LEFT = 66,
    CELL_TOP = 126,
    CELL_WIDTH = 104,
    CELL_HEIGHT = 54,
    CELL_LINE = 3,
    CELL_BARS = 10,
    CELL_PITCH = 9,
    CELL_BAR = 7,
    CELL_BAR_LEFT = CELL_LEFT + 8,
    CELL_INSET = 8,
    CELL_BOLT = 64,
    CHARGE_PERCENT_Y = 215,
    CHARGE_NOTE_Y = 236,
    FULL_PERCENT = 100
};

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

ECHO_NP_FACES_CODE static void draw_charge(Canvas *canvas, const LockLook *look)
{
    const Palette *palette = look->palette;
    Rect cell = {CELL_LEFT, CELL_TOP, CELL_WIDTH, CELL_HEIGHT};
    canvas_fill_rect(canvas, cell, palette->ink);
    canvas_fill_rect(canvas,
                     (Rect){cell.x + CELL_LINE, cell.y + CELL_LINE, cell.width - 2 * CELL_LINE,
                            cell.height - 2 * CELL_LINE},
                     palette->bg);
    canvas_fill_rect(canvas, (Rect){cell.x + cell.width, cell.y + 17, 5, cell.height - 34},
                     palette->ink);
    int percent = look->battery_percent;
    int lit = percent > 0 ? (percent * CELL_BARS + FULL_PERCENT - 1) / FULL_PERCENT : 0;
    Color charge = palette->meter != 0 ? palette->meter : palette->acc;
    for (int index = 0; index < CELL_BARS; index++) {
        canvas_fill_rect(canvas,
                         (Rect){CELL_BAR_LEFT + index * CELL_PITCH, cell.y + CELL_INSET, CELL_BAR,
                                cell.height - 2 * CELL_INSET},
                         index < lit ? charge : unlit_color(palette));
    }
    if (chrome_plugged()) {
        DrawFine centre = {(cell.x + cell.width / 2) * DRAW_PIXEL,
                           (cell.y + cell.height / 2) * DRAW_PIXEL};
        chrome_bolt(canvas, centre, CELL_BOLT * DRAW_PIXEL, palette->ink, palette->bg);
    }
    DrawText text = {.font = window_font_medium_24(), .color = palette->ink, .align = DRAW_CENTER};
    if (percent >= 0) {
        char number[8];
        StringBuilder builder = string_builder_make(number, sizeof number);
        string_builder_append_unsigned(&builder, (uint32_t)percent);
        string_builder_append_char(&builder, '%');
        draw_text(canvas, text, (Point){CENTRE_X, CHARGE_PERCENT_Y}, number);
    }
    text.font = &FONT_NEODIAL_MEDIUM_15;
    draw_text(canvas, text, (Point){CENTRE_X, CHARGE_NOTE_Y}, look->charge_note);
}

ECHO_NP_FACES_CODE void window_draw_lock(Canvas *canvas, const LockLook *look)
{
    const Palette *palette = look->palette;
    canvas_clear(canvas, palette->bg);
    chrome_status(canvas, palette, look->heading, look->battery_percent);
    lock_clock_draw(canvas, look->clock, palette);
    if (look->charge) {
        draw_charge(canvas, look);
    } else if (look->spectrum) {
        window_draw_meter(canvas, look->meter, palette, (MeterPlace){METER_TOP, LOCK_ROWS});
    } else {
        cover_draw(canvas, look->art, (Point){CENTRE_X, COVER_Y}, COVER_SIDE);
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
    }
}
