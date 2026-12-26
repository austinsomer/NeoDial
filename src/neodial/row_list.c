#include "neodial/row_list.h"

#include <stddef.h>

#include "gfx/text.h"

#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/motion.h"

enum {
    SCREEN_WIDTH = 240,
    LIST_TOP = 26,
    LIST_BOTTOM = 320,
    HINT_TOP = 284,
    HINT_Y = 306,
    TALL_BAND_Y = 124,
    TALL_BAND_HEIGHT = 44,
    TALL_PITCH = 48,
    COMPACT_BAND_Y = 120,
    COMPACT_BAND_HEIGHT = 36,
    COMPACT_PITCH = 40,
    NEAR = 500,
    TAB_SIZE = 30,
    TAB_RIGHT = 12,
    TITLE_X = 16,
    COMPACT_TITLE_X = 14,
    VALUE_X = 226,
    VALUE_GAP = 10,
    MARKER_X = 235,
    MARKER_WIDTH = 3,
    MARKER_TOP = 30,
    MARKER_TRACK = 284,
    MARKER_SHORTEST = 24,
    ROWS_SEEN = 6,
    MARKER_ROWS = 11,
    SWATCH_RADIUS = 9,
    SWATCH_LEFT = 188,
    SWATCH_MIDDLE = 202,
    SWATCH_RIGHT = 216,
    SWATCH_DOT = 4,
    SWATCH_ROOM = 54
};

void row_list_open(RowList *screen, int count, int selected, bool compact)
{
    pointer_list_init(&screen->list, count, selected);
    screen->compact = compact;
    screen->steady = false;
    screen->stale = true;
}

void row_list_turn(RowList *screen, int direction)
{
    pointer_list_turn(&screen->list, direction);
}

void row_list_refresh(RowList *screen)
{
    screen->stale = true;
}

void row_list_prepare(RowList *screen, ListRowSource source, void *context)
{
    int first = screen->list.selected - ROW_LIST_ABOVE;
    if (first == screen->window_first && !screen->stale) {
        return;
    }
    SlotSpan missing = {0, ROW_LIST_WINDOW};
    if (screen->steady && !screen->stale) {
        missing = pointer_list_shift(screen->rows, sizeof screen->rows[0], ROW_LIST_WINDOW,
                                     first - screen->window_first);
    }
    screen->window_first = first;
    screen->stale = false;
    for (int slot = missing.first; slot < missing.end; slot++) {
        ListRow *row = &screen->rows[slot];
        int index = first + slot;
        *row = (ListRow){.valid = false};
        row->valid = index >= 0 && index < screen->list.count && source(context, index, row);
    }
}

static const ListRow *row_at(const RowList *screen, int index)
{
    int slot = index - screen->window_first;
    if (slot < 0 || slot >= ROW_LIST_WINDOW || !screen->rows[slot].valid) {
        return NULL;
    }
    return &screen->rows[slot];
}

static void draw_value(Canvas *canvas, const ListRow *row, int baseline, bool on,
                       const Palette *palette)
{
    if (row->value[0] == '\0') {
        return;
    }
    bool off = row->value[0] == 'O' && row->value[1] == 'f' && row->value[2] == 'f';
    Color color =
        on ? (off ? palette->sel_mute : palette->sel_ink) : (off ? palette->mute : palette->ink);
    DrawText value = {.font = &FONT_NEODIAL_REGULAR_12, .color = color, .align = DRAW_RIGHT};
    draw_text(canvas, value, (Point){VALUE_X, baseline}, row->value);
}

static int title_room(const ListRow *row, int x)
{
    int value = row->value[0] != '\0' ? text_width(&FONT_NEODIAL_REGULAR_12, row->value) : 0;
    return VALUE_X - x - (value > 0 ? value + VALUE_GAP : 0);
}

static DrawText tall_title(const ListRow *row)
{
    return (DrawText){.font = &FONT_NEODIAL_MEDIUM_15, .max_width = title_room(row, TITLE_X)};
}

static DrawText tall_detail(const ListRow *row)
{
    return (DrawText){.font = &FONT_NEODIAL_REGULAR_11, .max_width = title_room(row, TITLE_X)};
}

static DrawText compact_title(const ListRow *row, bool on)
{
    return (DrawText){.font = on ? &FONT_NEODIAL_MEDIUM_15 : &FONT_NEODIAL_REGULAR_12,
                      .max_width = title_room(row, COMPACT_TITLE_X)};
}

int row_list_hidden(const RowList *screen)
{
    const ListRow *row = row_at(screen, screen->list.selected);
    if (row == NULL) {
        return 0;
    }
    if (screen->compact) {
        return draw_text_hidden(compact_title(row, true), row->title);
    }
    int title = draw_text_hidden(tall_title(row), row->title);
    int detail = draw_text_hidden(tall_detail(row), row->detail);
    return title > detail ? title : detail;
}

static void draw_tall_row(Canvas *canvas, const RowList *screen, int index, RowListLook look)
{
    const Palette *palette = look.palette;
    const ListRow *row = row_at(screen, index);
    if (row == NULL) {
        return;
    }
    int32_t distance = pointer_list_offset(&screen->list, index);
    int top = TALL_BAND_Y + (int)(distance * TALL_PITCH / MOTION_ONE);
    bool on = distance > -NEAR && distance < NEAR;
    if (row->marked) {
        canvas_fill_rect(canvas, (Rect){0, top, 4, TALL_BAND_HEIGHT}, palette->acc);
    }
    Color ink = on ? palette->sel_ink : (row->dim ? palette->mute : palette->ink);
    DrawText title = tall_title(row);
    title.color = row->marked && !on ? palette->acc : ink;
    title.glide = on ? look.glide : 0;
    bool detailed = row->detail[0] != '\0';
    draw_text(canvas, title, (Point){TITLE_X, detailed ? top + 20 : top + 27}, row->title);
    if (detailed) {
        DrawText detail = tall_detail(row);
        detail.color = row->marked ? palette->acc : (on ? palette->sel_mute : palette->mute);
        detail.glide = on ? look.glide : 0;
        draw_text(canvas, detail, (Point){TITLE_X, top + 34}, row->detail);
    }
    draw_value(canvas, row, top + 27, on, palette);
}

static void draw_swatch_ground(Canvas *canvas, int y, int radius, Color left, Color right)
{
    int height = 2 * radius + 1;
    draw_round(canvas, (DrawPolar){SWATCH_LEFT, y, radius}, left);
    draw_round(canvas, (DrawPolar){SWATCH_RIGHT, y, radius}, right);
    canvas_fill_rect(canvas, (Rect){SWATCH_LEFT, y - radius, SWATCH_MIDDLE - SWATCH_LEFT, height},
                     left);
    canvas_fill_rect(
        canvas, (Rect){SWATCH_MIDDLE, y - radius, SWATCH_RIGHT - SWATCH_MIDDLE + 1, height}, right);
}

static void draw_swatch(Canvas *canvas, PaletteKind kind, int y, Color outline)
{
    if (y + SWATCH_RADIUS + 2 < LIST_TOP || y - SWATCH_RADIUS - 2 >= LIST_BOTTOM) {
        return;
    }
    const Palette *day = palette_of(kind);
    const Palette *night = kind == PALETTE_AUTO ? palette_of(PALETTE_INK) : day;
    draw_swatch_ground(canvas, y, SWATCH_RADIUS + 1, outline, outline);
    draw_swatch_ground(canvas, y, SWATCH_RADIUS, day->bg, night->bg);
    draw_round(canvas, (DrawPolar){SWATCH_LEFT, y, SWATCH_DOT}, day->ink);
    draw_round(canvas, (DrawPolar){SWATCH_MIDDLE, y, SWATCH_DOT}, day->acc);
    draw_round(canvas, (DrawPolar){SWATCH_RIGHT, y, SWATCH_DOT},
               kind == PALETTE_AUTO ? night->ink : day->sel_bg);
}

static void draw_compact_row(Canvas *canvas, const RowList *screen, int index, RowListLook look)
{
    const Palette *palette = look.palette;
    const ListRow *row = row_at(screen, index);
    if (row == NULL) {
        return;
    }
    int32_t distance = pointer_list_offset(&screen->list, index);
    int top = COMPACT_BAND_Y + (int)(distance * COMPACT_PITCH / MOTION_ONE);
    bool on = distance > -NEAR && distance < NEAR;
    DrawText key = compact_title(row, on);
    key.color = on ? palette->sel_ink : palette->key;
    key.glide = on ? look.glide : 0;
    draw_text(canvas, key, (Point){COMPACT_TITLE_X, top + 23}, row->title);
    DrawText value = {.font = &FONT_NEODIAL_REGULAR_12,
                      .color = on ? palette->sel_ink : palette->ink,
                      .align = DRAW_RIGHT};
    int value_x = VALUE_X;
    if (look.swatches) {
        value_x -= SWATCH_ROOM;
        draw_swatch(canvas, (PaletteKind)index, top + COMPACT_BAND_HEIGHT / 2,
                    on ? palette->sel_mute : palette->mute);
    }
    draw_text(canvas, value, (Point){value_x, top + 23}, row->value);
}

static void draw_letter_tab(Canvas *canvas, char letter, int band_middle, const Palette *palette)
{
    Rect tab = {SCREEN_WIDTH - TAB_RIGHT - TAB_SIZE, band_middle - TAB_SIZE / 2, TAB_SIZE,
                TAB_SIZE};
    draw_pill(canvas, tab, palette->acc);
    char text[2] = {letter, '\0'};
    DrawText style = {.font = &FONT_NEODIAL_MEDIUM_15, .color = palette->bg, .align = DRAW_CENTER};
    draw_text(canvas, style, (Point){tab.x + TAB_SIZE / 2, band_middle + 6}, text);
}

static void draw_marker(Canvas *canvas, const PointerList *list, Color color, uint8_t alpha)
{
    if (alpha == 0 || list->count < MARKER_ROWS) {
        return;
    }
    int height = MARKER_TRACK * ROWS_SEEN / list->count;
    height = height < MARKER_SHORTEST ? MARKER_SHORTEST : height;
    int64_t last = (int64_t)(list->count - 1) * MOTION_ONE;
    int64_t position = list->position < 0 ? 0 : (list->position > last ? last : list->position);
    int down = (int)(position * (MARKER_TRACK - height) * DRAW_PIXEL / last);
    int top = MARKER_TOP + down / DRAW_PIXEL;
    int part = down % DRAW_PIXEL;
    canvas_blend_rect(canvas, (Rect){MARKER_X, top, MARKER_WIDTH, 1}, color,
                      draw_alpha((uint8_t)(alpha * (DRAW_PIXEL - part) / DRAW_PIXEL)));
    canvas_blend_rect(canvas, (Rect){MARKER_X, top + 1, MARKER_WIDTH, height - 1}, color,
                      draw_alpha(alpha));
    canvas_blend_rect(canvas, (Rect){MARKER_X, top + height, MARKER_WIDTH, 1}, color,
                      draw_alpha((uint8_t)(alpha * part / DRAW_PIXEL)));
}

void row_list_draw(Canvas *canvas, const RowList *screen, RowListLook look)
{
    const Palette *palette = look.palette;
    canvas_clear(canvas, palette->bg);
    chrome_status(canvas, palette, look.label, look.battery_percent);
    int band_y = screen->compact ? COMPACT_BAND_Y : TALL_BAND_Y;
    int band_height = screen->compact ? COMPACT_BAND_HEIGHT : TALL_BAND_HEIGHT;
    int bottom = look.hint != NULL ? HINT_TOP : LIST_BOTTOM;
    if (screen->list.count > 0) {
        canvas_fill_rect(canvas, (Rect){0, band_y, SCREEN_WIDTH, band_height}, palette->sel_bg);
    }
    Canvas rows = canvas_clipped(canvas, (Rect){0, LIST_TOP, SCREEN_WIDTH, bottom - LIST_TOP});
    for (int index = screen->window_first; index < screen->window_first + ROW_LIST_WINDOW;
         index++) {
        if (screen->compact) {
            draw_compact_row(&rows, screen, index, look);
        } else {
            draw_tall_row(&rows, screen, index, look);
        }
    }
    if (screen->list.count > 0) {
        draw_pointer_right(canvas, (Point){7, band_y + band_height / 2}, 7, palette->acc);
    }
    draw_marker(canvas, &screen->list, palette->mute, look.marker);
    if (look.letter != '\0' && screen->list.count > 0) {
        draw_letter_tab(canvas, look.letter, band_y + band_height / 2, palette);
    }
    if (look.hint != NULL) {
        DrawText hint = {
            .font = &FONT_NEODIAL_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
        draw_text(canvas, hint, (Point){SCREEN_WIDTH / 2, HINT_Y}, look.hint);
    }
}
