#pragma once

#include <stddef.h>
#include <stdint.h>

enum {
    POINTER_LIST_NO_WINDOW = -1000
};

typedef struct PointerList {
    int count;
    int selected;
    int32_t position;
    int32_t lead;
} PointerList;

typedef struct SlotSpan {
    int first;
    int end;
} SlotSpan;

void pointer_list_init(PointerList *list, int count, int selected);
void pointer_list_place(PointerList *list, int32_t position);
void pointer_list_turn(PointerList *list, int steps);
void pointer_list_update(PointerList *list, uint32_t fraction);
int32_t pointer_list_offset(const PointerList *list, int index);
SlotSpan pointer_list_shift(void *slots, size_t slot_bytes, int window, int moved);
