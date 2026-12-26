#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/canvas.h"
#include "neodial/palette.h"
#include "neodial/pointer_list.h"

enum {
    ROW_LIST_WINDOW = 9,
    ROW_LIST_ABOVE = 4,
    ROW_TEXT_BYTES = 80,
    ROW_VALUE_BYTES = 24
};

typedef struct ListRow {
    bool valid;
    bool dim;
    bool marked;
    bool song;
    char title[ROW_TEXT_BYTES];
    char detail[ROW_TEXT_BYTES];
    char value[ROW_VALUE_BYTES];
} ListRow;

typedef bool (*ListRowSource)(void *context, int index, ListRow *row);

typedef struct RowList {
    PointerList list;
    bool compact;
    bool stale;
    bool steady;
    int window_first;
    ListRow rows[ROW_LIST_WINDOW];
} RowList;

typedef struct RowListLook {
    const Palette *palette;
    int battery_percent;
    const char *label;
    const char *note;
    const char *hint;
    char letter;
    int glide;
} RowListLook;

void row_list_open(RowList *screen, int count, int selected, bool compact);
void row_list_turn(RowList *screen, int direction);
void row_list_refresh(RowList *screen);
void row_list_prepare(RowList *screen, ListRowSource source, void *context);
const ListRow *row_list_selected(const RowList *screen);
int row_list_hidden(const RowList *screen);
void row_list_draw(Canvas *canvas, const RowList *screen, RowListLook look);
