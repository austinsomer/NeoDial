#include "neodial/block_view.h"

#include <stdbool.h>
#include <stddef.h>

#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/motion.h"

enum {
    WIDTH = 240,
    COLUMNS = 24,
    ROWS = 18,
    LEFT = 13,
    TOP = 70,
    PITCH = 9,
    SIDE = 7,
    UNLIT_ALPHA = 110,
    LETTER_ROWS = 7,
    LETTER_COLUMNS = 5,
    LETTER_GAP = 1,
    HIGH_LINE = 10,
    LOW_LINE = 1,
    WHOLE = 1000,
    PERCENT_STEP = 10,
    TITLE_BASELINE = 46,
    NOTE_BASELINE = 258,
    NOTE_GAP = 18,
    SINE_ONE = 32767,
    FAST_TURN = 95,
    SLOW_TURN = 57,
    FAST_SPREAD = 6100,
    SLOW_SPREAD = 2700,
    SWAY = 650,
    SWAY_MS = 160,
    PEAK_MS = 70,
    PEAK_LOOKS = 3,
    DANCE_MS = 500,
    SWEEP_MS = 11,
    FALL_MS = 330,
    CALM_TURN = 3,
    UPDATE_ROWS = 7,
    CALM_ROWS = 3,
    BUSY_ROWS = 9,
    BUSY_TURN = 1,
    TICK_LEFT = 2,
    TICK_TURN = 7,
    TICK_RIGHT = 21,
    TICK_LOW = 1,
    TICK_THICK = 4,
    TICK_FROM_MS = 260,
    TICK_STEP_MS = 24
};

typedef struct Letter {
    char name;
    uint8_t columns;
    uint8_t rows[LETTER_ROWS];
} Letter;

typedef struct Block {
    int column;
    int row;
} Block;

typedef struct Blocks {
    Canvas *canvas;
    Color unlit;
    Color lit;
    Color peak;
    Color letter;
} Blocks;

typedef struct Bar {
    int level;
    int peak;
} Bar;

static const Letter LETTERS[] = {
    {'0', 5, {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', 5, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', 5, {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
    {'3', 5, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', 5, {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', 5, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', 5, {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', 5, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', 5, {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', 5, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'%', 5, {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}},
    {'U', 5, {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'S', 5, {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'B', 5, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'N', 5, {0x11, 0x19, 0x19, 0x15, 0x13, 0x13, 0x11}},
    {'E', 5, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'O', 5, {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'D', 5, {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'I', 3, {0x07, 0x02, 0x02, 0x02, 0x02, 0x02, 0x07}},
    {'A', 5, {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'L', 5, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
};

static const uint8_t SHAPE[COLUMNS] = {11, 14, 16, 17, 16, 14, 13, 14, 15, 14, 12, 11,
                                       12, 13, 12, 10, 9,  10, 9,  8,  7,  6,  5,  4};

static Blocks blocks_of(Canvas *canvas, const Palette *palette)
{
    bool themed = palette->meter != 0;
    return (Blocks){.canvas = canvas,
                    .unlit = draw_fade(palette->bg, palette->faint, UNLIT_ALPHA),
                    .lit = themed ? palette->meter : palette->acc,
                    .peak = themed ? palette->acc : palette->ink,
                    .letter = palette->ink};
}

static void fill(const Blocks *blocks, Block block, Color color)
{
    int y = TOP + (ROWS - 1 - block.row) * PITCH;
    canvas_fill_rect(blocks->canvas, (Rect){LEFT + block.column * PITCH, y, SIDE, SIDE}, color);
}

static void draw_bar(const Blocks *blocks, int column, Bar bar)
{
    for (int row = 0; row < ROWS; row++) {
        Color color = row < bar.level ? blocks->lit : blocks->unlit;
        fill(blocks, (Block){column, row}, row == bar.peak - 1 ? blocks->peak : color);
    }
}

static const Letter *letter_of(char name)
{
    const Letter *letter = LETTERS;
    while (letter->name != name) {
        letter++;
    }
    return letter;
}

static int text_columns(const char *text)
{
    int columns = -LETTER_GAP;
    for (; *text != '\0'; text++) {
        columns += letter_of(*text)->columns + LETTER_GAP;
    }
    return columns;
}

static void write_line(const Blocks *blocks, const char *text, int line, const int *covered)
{
    int left = (COLUMNS - text_columns(text)) / 2;
    for (; *text != '\0'; text++) {
        const Letter *letter = letter_of(*text);
        for (int across = 0; across < letter->columns; across++) {
            int column = left + across;
            for (int down = 0; down < LETTER_ROWS; down++) {
                int row = line + LETTER_ROWS - 1 - down;
                bool inked = letter->rows[down] >> (letter->columns - 1 - across) & 1;
                if (inked && (covered == NULL || row >= covered[column])) {
                    fill(blocks, (Block){column, row}, blocks->letter);
                }
            }
        }
        left += letter->columns + LETTER_GAP;
    }
}

static void draw_name(const Blocks *blocks, const int *covered)
{
    write_line(blocks, "NEO", HIGH_LINE, covered);
    write_line(blocks, "DIAL", LOW_LINE, covered);
}

static int swaying(int column, uint32_t time_ms, int sway)
{
    int turned = (int)(time_ms % 36000);
    int wave = draw_sin(column * FAST_SPREAD + turned * FAST_TURN) +
               draw_sin(column * SLOW_SPREAD - turned * SLOW_TURN);
    int low = (2 * SINE_ONE + wave) / (4 * SINE_ONE / WHOLE);
    return WHOLE - low * sway / WHOLE;
}

static int dancing(int column, uint32_t elapsed_ms)
{
    int grown = elapsed_ms < SWAY_MS ? (int)elapsed_ms : SWAY_MS;
    return (SHAPE[column] * swaying(column, elapsed_ms, SWAY * grown / SWAY_MS) + WHOLE / 2) /
           WHOLE;
}

static Bar dancing_bar(int column, uint32_t elapsed_ms)
{
    Bar bar = {.level = dancing(column, elapsed_ms)};
    bar.peak = bar.level;
    for (int look = 1; look < PEAK_LOOKS; look++) {
        uint32_t back = (uint32_t)look * PEAK_MS;
        int before = dancing(column, elapsed_ms > back ? elapsed_ms - back : 0);
        bar.peak = before > bar.peak ? before : bar.peak;
    }
    return bar;
}

static int fallen(int top, uint32_t elapsed_ms)
{
    int time = elapsed_ms < FALL_MS ? (int)elapsed_ms : FALL_MS;
    int left = top - ROWS * time * time / (FALL_MS * FALL_MS);
    return left > 0 ? left : 0;
}

void block_loading_draw(Canvas *canvas, const Palette *palette, int loaded)
{
    canvas_clear(canvas, palette->bg);
    Blocks blocks = blocks_of(canvas, palette);
    for (int column = 0; column < COLUMNS; column++) {
        int level = (SHAPE[column] * loaded + WHOLE / 2) / WHOLE;
        draw_bar(&blocks, column, (Bar){level, level});
    }
}

void block_intro_draw(Canvas *canvas, const Palette *palette, uint32_t elapsed_ms)
{
    canvas_clear(canvas, palette->bg);
    Blocks blocks = blocks_of(canvas, palette);
    int covered[COLUMNS];
    for (int column = 0; column < COLUMNS; column++) {
        uint32_t drop_ms = DANCE_MS + (uint32_t)column * SWEEP_MS;
        bool dropped = elapsed_ms > drop_ms;
        Bar bar = dancing_bar(column, dropped ? drop_ms : elapsed_ms);
        covered[column] = ROWS;
        if (dropped) {
            bar.level = fallen(bar.level, elapsed_ms - drop_ms);
            bar.peak = fallen(bar.peak, elapsed_ms - drop_ms);
            covered[column] = bar.peak;
        }
        draw_bar(&blocks, column, bar);
    }
    draw_name(&blocks, covered);
}

static void draw_note(Canvas *canvas, const Palette *palette, const char *text)
{
    DrawText note = {
        .font = &FONT_NEODIAL_REGULAR_12, .color = palette->mute, .align = DRAW_CENTER};
    chrome_paragraph(canvas, note, NOTE_BASELINE, NOTE_GAP, text);
}

void block_name_draw(Canvas *canvas, const Palette *palette, const char *caption)
{
    block_loading_draw(canvas, palette, 0);
    Blocks blocks = blocks_of(canvas, palette);
    draw_name(&blocks, NULL);
    draw_note(canvas, palette, caption);
}

static void draw_title(Canvas *canvas, const Palette *palette, const char *text)
{
    DrawText title = {.font = &FONT_NEODIAL_MEDIUM_15, .color = palette->ink, .align = DRAW_CENTER};
    draw_text(canvas, title, (Point){WIDTH / 2, TITLE_BASELINE}, text);
}

static void draw_number(const Blocks *blocks, int percent)
{
    char text[8];
    StringBuilder builder = string_builder_make(text, sizeof text);
    string_builder_append_unsigned(&builder, (uint32_t)percent);
    string_builder_append(&builder, "%");
    write_line(blocks, text, HIGH_LINE, NULL);
}

void block_update_draw(Canvas *canvas, const Palette *palette, const UpdateLook *look)
{
    canvas_clear(canvas, palette->bg);
    draw_title(canvas, palette, look->title);
    Blocks blocks = blocks_of(canvas, palette);
    int permille = look->permille == UPDATE_NO_NUMBER ? 0 : look->permille;
    bool done = permille >= WHOLE;
    for (int column = 0; column < COLUMNS; column++) {
        int part = permille * COLUMNS - column * WHOLE;
        part = part < 0 ? 0 : (part > WHOLE ? WHOLE : part);
        int sway = done ? 0 : SWAY;
        int level = UPDATE_ROWS * swaying(column, look->now_ms / CALM_TURN, sway) / WHOLE;
        level = (level < 1 ? 1 : level) * part;
        level = (level + WHOLE - 1) / WHOLE;
        draw_bar(&blocks, column, (Bar){level, part < WHOLE ? level : 0});
    }
    if (look->permille != UPDATE_NO_NUMBER) {
        draw_number(&blocks, permille / PERCENT_STEP);
    }
    draw_note(canvas, palette, look->note);
}

static Bar connected_bar(int column, const UsbLook *look)
{
    int calm = CALM_ROWS * swaying(column, look->now_ms / CALM_TURN, SWAY);
    int busy = BUSY_ROWS * swaying(column, look->now_ms / BUSY_TURN, SWAY);
    int level = (calm + (busy - calm) / WHOLE * look->energy + WHOLE / 2) / WHOLE;
    Bar bar = {.level = level < 1 ? 1 : level};
    bar.peak = look->energy > WHOLE / 2 ? bar.level : 0;
    uint32_t started_ms = (uint32_t)column * SWEEP_MS;
    if (look->connected_ms < started_ms) {
        return (Bar){0, 0};
    }
    int surge = fallen(SHAPE[column], look->connected_ms - started_ms);
    return surge > bar.level ? (Bar){surge, surge} : bar;
}

void block_usb_draw(Canvas *canvas, const Palette *palette, const UsbLook *look)
{
    canvas_clear(canvas, palette->bg);
    draw_title(canvas, palette, look->title);
    Blocks blocks = blocks_of(canvas, palette);
    int covered[COLUMNS];
    for (int column = 0; column < COLUMNS; column++) {
        Bar bar = look->connected ? connected_bar(column, look) : (Bar){0, 0};
        covered[column] = bar.level > 0 ? bar.level : ROWS;
        draw_bar(&blocks, column, bar);
    }
    if (look->connected) {
        write_line(&blocks, "USB", HIGH_LINE, covered);
    }
    draw_note(canvas, palette, look->note);
}

static int tick_row(int column)
{
    return TICK_LOW + (column < TICK_TURN ? TICK_TURN - column : column - TICK_TURN);
}

static void draw_check(const Blocks *blocks, uint32_t elapsed_ms)
{
    for (int column = TICK_LEFT; column < TICK_RIGHT; column++) {
        uint32_t from_ms = TICK_FROM_MS + (uint32_t)(column - TICK_LEFT) * TICK_STEP_MS;
        if (elapsed_ms < from_ms) {
            return;
        }
        bool fresh = elapsed_ms < from_ms + 2 * TICK_STEP_MS;
        for (int row = 0; row < TICK_THICK; row++) {
            fill(blocks, (Block){column, tick_row(column) + row},
                 fresh ? blocks->peak : blocks->lit);
        }
    }
}

void block_safe_draw(Canvas *canvas, const Palette *palette, const SafeLook *look)
{
    canvas_clear(canvas, palette->bg);
    draw_title(canvas, palette, look->title);
    Blocks blocks = blocks_of(canvas, palette);
    for (int column = 0; column < COLUMNS; column++) {
        int level = fallen(SHAPE[column] / 2, look->elapsed_ms);
        draw_bar(&blocks, column, (Bar){level, level});
    }
    draw_check(&blocks, look->elapsed_ms);
    draw_note(canvas, palette, look->note);
}
