#include "neodial/pointer_list.h"

#include <string.h>

#include "neodial/motion.h"

static int clamp_index(int index, int count)
{
    if (index >= count) {
        index = count - 1;
    }
    return index < 0 ? 0 : index;
}

void pointer_list_place(PointerList *list, int32_t position)
{
    list->position = position;
    list->lead = position;
}

void pointer_list_init(PointerList *list, int count, int selected)
{
    *list = (PointerList){.count = count, .selected = clamp_index(selected, count)};
    pointer_list_place(list, list->selected * MOTION_ONE);
}

static void wrap_to(PointerList *list, int index, int arriving)
{
    list->selected = index;
    pointer_list_place(list, (index - arriving) * MOTION_ONE);
}

void pointer_list_turn(PointerList *list, int steps)
{
    int target = clamp_index(list->selected + steps, list->count);
    if (target != list->selected || steps == 0 || list->count < 2) {
        list->selected = target;
        return;
    }
    if (steps > 0) {
        wrap_to(list, 0, 1);
    } else {
        wrap_to(list, list->count - 1, -1);
    }
}

void pointer_list_update(PointerList *list, uint32_t fraction)
{
    uint32_t glide = motion_glide_fraction(fraction);
    list->lead = motion_approach(list->lead, list->selected * MOTION_ONE, glide);
    list->position = motion_approach(list->position, list->lead, glide);
}

int32_t pointer_list_offset(const PointerList *list, int index)
{
    return index * MOTION_ONE - list->position;
}

SlotSpan pointer_list_shift(void *slots, size_t slot_bytes, int window, int moved)
{
    if (moved >= window || moved <= -window) {
        return (SlotSpan){0, window};
    }
    uint8_t *bytes = slots;
    if (moved >= 0) {
        int kept = window - moved;
        memmove(bytes, bytes + (size_t)moved * slot_bytes, (size_t)kept * slot_bytes);
        return (SlotSpan){kept, window};
    }
    memmove(bytes + (size_t)-moved * slot_bytes, bytes, (size_t)(window + moved) * slot_bytes);
    return (SlotSpan){0, -moved};
}
